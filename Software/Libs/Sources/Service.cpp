/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   BCKYRD's service (see Service.hpp).
 ******************************************************************************
 */

#include "Service.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "RaceSettings.hpp"
#include "SDK/Tools/FirmwareVersion.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/Messages/AccessoryMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/Timer/Timer.hpp"

#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsLocation.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsSpeed.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserPressure.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateEx.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryMetrics.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryCharging.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserWristMotion.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserFusionRaw.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserRunningCadence.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

using Backyard::CloseBy;
using Backyard::Warning;
using Note   = SDK::Message::RequestBuzzerPlay::Note;
using Effect = SDK::Message::RequestVibroPlay::Effect;

namespace
{

constexpr uint16_t kC6 = 1047;
constexpr uint16_t kC7 = 2093;
constexpr uint16_t kE7 = 2637;
constexpr uint16_t kG7 = 3136;
constexpr uint16_t kC8 = 4186;

template <typename T, size_t N>
constexpr uint8_t countOf(const T (&)[N])
{
    return static_cast<uint8_t>(N);
}

Race::Phase toView(Backyard::Phase p)
{
    switch (p) {
    case Backyard::Phase::Waiting:  return Race::Phase::Waiting;
    case Backyard::Phase::Run:      return Race::Phase::Run;
    case Backyard::Phase::Rest:     return Race::Phase::Rest;
    case Backyard::Phase::Finished: return Race::Phase::Finished;
    case Backyard::Phase::Idle:
    default:                        return Race::Phase::Ready;
    }
}

} // namespace

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mSettings{}
    , mSettingsSerializer(mKernel, "settings.json")
    , mRace(mRecord)
    , mStore(mKernel.fs, "race.bin")
    , mLastStore(mKernel.fs, "last.bin")
    , mFit(mKernel, "Activity")
    , mSensorGpsLocation(SDK::Sensor::Type::GPS_LOCATION, skSamplePeriod, skSampleLatency)
    , mSensorGpsSpeed(SDK::Sensor::Type::GPS_SPEED, skSamplePeriod, skSampleLatency)
    , mSensorPressure(SDK::Sensor::Type::PRESSURE, skSamplePeriod, skSampleLatency)
    , mSensorHr(SDK::Sensor::Type::HEART_RATE_EX, skSamplePeriod, skSampleLatency)
    , mSensorBatteryLevel(SDK::Sensor::Type::BATTERY_LEVEL)
    , mSensorBatteryMetrics(SDK::Sensor::Type::BATTERY_METRICS, skSamplePeriod, skSampleLatency)
    , mSensorBatteryCharging(SDK::Sensor::Type::BATTERY_CHARGING, 0, 0)
    , mSensorWristMotion(SDK::Sensor::Type::WRIST_MOTION)
    , mSensorFusion(SDK::Sensor::Type::FUSION_RAW, 1000.0f / skFusionSampleRateHz, 100)
    , mSensorRunningCadence(SDK::Sensor::Type::RUNNING_CADENCE, skSamplePeriod, skSampleLatency)
    , mTimeTracker(kernel.sys)
    , mAltitudeFilter(0.8f)
    , mAltitudeCounter()
    , mBatterySoc(kernel.sys)
    , mBatteryVoltage(kernel.sys)
{
    mSpeedFilter.init(0.5f, 300.0f);
    mHrCounter.init(20.0f, 300.0f);
    mAltitudeCounter.init(2.0f);

    WristTiltDetector::Config config{};
    config.sampleRateHz = skFusionSampleRateHz;
    mWristTiltDetector.setConfig(config);
    mWristTiltDetector.setListener(this);

    std::memcpy(mHrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(mHrThresholds));
    mRace.setSink(this);
}

Service::~Service()
{
    disconnectSensors();
    setGps(false);
}

// =============================================================================
// The main loop
// =============================================================================

void Service::run()
{
    LOG_INFO("Started\n");

    mTimeTracker.init();
    mTime.anchor(static_cast<int64_t>(std::time(nullptr)), mKernel.sys.getTimeMs());

    if (!mSettingsSerializer.load(mSettings)) {
        LOG_WARNING("No settings, using the defaults\n");
    }
    // The charging screen stays off from the start, so a wall charger never
    // takes BCKYRD off the screen.
    setCapabilities();

    // A FIT file a power cut left open is finished first.
    if (mFit.recoverInterrupted()) {
        LOG_INFO("Recovered an interrupted activity\n");
        notifyNewActivity();
    }

    mHasLastRace = mLastStore.load(mLastRace);

    // The race state file: a race to carry on with, or the last one's laps.
    if (mStore.load(mRecord) && mRace.resume()) {
        if (mRace.endIfLeftOff(now())) {
            // Left off 12 hours or more (flat, or forgotten): the race ended
            // when the watch went off, rather than with every bell since as a
            // lap. Its summary shows when the screens start.
            LOG_INFO("Race left off since %ld: it ended then\n", static_cast<long>(mRecord.clock.endUtc));
            mEndedUnseen = true;
            endRace();
        } else {
            LOG_INFO("Race resumed, lap %u\n", static_cast<unsigned>(mRace.clock().lap()));
            mResumed = true;
            mDistance.reset();
            mDistanceUsedM = 0;
            // The battery goes in the FIT records every 5 minutes, as from a start.
            mBatterySoc.reset(skBatteryLogPeriodMs);
            mBatteryVoltage.reset(skBatteryLogPeriodMs);
            connectSensors();
            updateGps();
            // Bells that rang while the watch was off end their laps now.
            second(now());
        }
    }

    SDK::Timer guiInitTimeout(TIMER_SECONDS(5));
    guiInitTimeout.start();

    while (true) {
        SDK::MessageBase* msg;
        if (mKernel.comm.getMessage(msg, 200)) {
            switch (msg->getType()) {
            case SDK::MessageType::COMMAND_APP_STOP:
                LOG_INFO("Stopped by the system\n");
                onKernelStop();
                mKernel.comm.releaseMessage(msg);
                return;

            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                LOG_INFO("Screens running\n");
                onStartGUI();
                break;

            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                LOG_INFO("Screens stopped\n");
                onStopGUI();
                break;

            case CustomMessage::SETTINGS_SAVE:
                handleEvent(*static_cast<CustomMessage::SettingsSave*>(msg));
                break;
            case CustomMessage::RACE_START:
                handleEvent(*static_cast<CustomMessage::RaceStart*>(msg));
                break;
            case CustomMessage::RACE_CLOSE_LAP:
                handleCloseLap();
                break;
            case CustomMessage::RACE_UNDO:
                handleUndo();
                break;
            case CustomMessage::RACE_STILL_IN:
                handleStillIn();
                break;
            case CustomMessage::RACE_END:
                handleEvent(*static_cast<CustomMessage::RaceEnd*>(msg));
                break;
            case CustomMessage::LAP_PAGE_REQUEST:
                handleEvent(*static_cast<CustomMessage::LapPageRequest*>(msg));
                break;

            case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                auto* event = static_cast<SDK::Message::Sensor::EventData*>(msg);
                SDK::Sensor::DataBatch batch(event->data, event->count, event->stride);
                handleSensorsData(event->handle, batch);
            } break;

            case SDK::MessageType::EVENT_ACCESSORY_STATUS: {
                auto* evt = static_cast<SDK::Message::Accessory::EventStatus*>(msg);
                LOG_INFO("Accessory status: state %u\n", evt->state);
                SDK::send_msg<CustomMessage::AccessoryStatusUpd>(mKernel, evt->state, evt->name);
            } break;

            default:
                break;
            }
            mKernel.comm.releaseMessage(msg);
        }

        const int64_t t = now();
        if (t != mLastTickUtc) {
            second(t);
        }

        // Without screens and without a race there is nothing to do.
        if (!mGuiStarted && !inRace() && guiInitTimeout.expired()) {
            LOG_INFO("No screens and no race, exiting\n");
            return;
        }
    }
}

int64_t Service::now()
{
    const uint32_t ms = mKernel.sys.getTimeMs();
    // The watch's clock may be set (by GPS or the phone) while the app runs:
    // follow a small change, never a jump. The race clock never goes back.
    mTime.sync(static_cast<int64_t>(std::time(nullptr)), ms);
    return mTime.now(ms);
}

void Service::second(int64_t t)
{
    mLastTickUtc = t;

    updateGps();

    // The live speed, once a second.
    mSpeedFilter.tick(mGpsSpeedMs, mGpsSpeedValid && mGpsSpeedFresh,
                      mGps.latitude, mGps.longitude, mGps.fix && mGpsPosFresh);
    mGpsSpeedFresh = false;
    mGpsPosFresh   = false;

    if (mGuiStarted) {
        std::tm local = mTimeTracker.getLocalTime(static_cast<std::time_t>(t));
        SDK::send_msg<CustomMessage::Time>(mKernel, local);
        SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));
        if (mPrevFix != mGps.fix) {
            mPrevFix = mGps.fix;
            SDK::send_msg<CustomMessage::GpsFix>(mKernel, mGps.fix);
        }
    }

    if (!inRace()) {
        return;
    }
    connectSensors();

#ifdef BCKYRD_TEST_YARDS
    // Test build: the battery's draw, to measure what GPS in rests saves.
    const uint32_t ms = mKernel.sys.getTimeMs();
    if (ms - mBatteryLogMs >= skBatteryLogMs) {
        mBatteryLogMs     = ms;
        const long tenths = std::lround(mBatteryAvgMa * 10.0f);
        const long mag    = tenths < 0 ? -tenths : tenths;
        LOG_INFO("Battery %u%%, average %s%ld.%ld mA, %s, GPS %s, screens %s, lap %u %s\n",
                 static_cast<unsigned>(mBatterySoc.get()), tenths < 0 ? "-" : "", mag / 10, mag % 10,
                 mCharging ? "charging" : "not charging", mGpsOn ? "on" : "off", mGuiStarted ? "on" : "off",
                 static_cast<unsigned>(mRace.clock().lap()),
                 mRace.clock().phase() == Backyard::Phase::Rest ? "REST" : "RUN");
    }
#endif

    // This second's metres and heart rate belong to the phase it was in, so
    // they go in before the tick.
    const uint32_t total = mDistance.totalM();
    const uint32_t metres = total - mDistanceUsedM;
    mDistanceUsedM = total;
    mRace.addDistance(metres);
    const uint16_t hr = currentHr();
    mRace.addHr(hr);

    const Backyard::TickResult r = mRace.tick(t);
    if (r.ended) {
        raceOver(r);
        return;
    }
    const Backyard::Phase phase  = mRace.clock().phase();

    // The FIT file starts at the first bell, and again after a restart.
    const bool racing = phase == Backyard::Phase::Run || phase == Backyard::Phase::Rest;
    if (racing && !mFitOpen) {
        openFit(mRecord.fitParts == 0 ? mRace.clock().startUtc() : t);
    }

    Race::Event event = Race::Event::None;
    uint32_t    countdown = 0;
    if (r.out) {
        event = Race::Event::Out;
        playOut();
        if (!mGuiStarted) {
            mOutUnseen = true;
        }
    } else if (r.warning == Warning::Go) {
        event = Race::Event::Go;
        playGo();
    } else if (r.warning != Warning::None && setup().warnings) {
        event     = r.warning == Warning::FiveMin ? Race::Event::FiveMin
                  : r.warning == Warning::OneMin  ? Race::Event::OneMin
                                                  : Race::Event::Countdown;
        countdown = r.countdown;
        playWarning(r.warning, r.countdown);
    }
    if (r.bells > 0 && phase == Backyard::Phase::Run) {
        runStarts();
    }

    // At distance: the lap finishes itself, with the same Undo.
    if (setup().lapClose == Race::LapClose::AtDistance && mRace.autoClose()) {
        LOG_INFO("Lap %u finished at distance\n", static_cast<unsigned>(mRace.clock().lap()));
        endStretch(mRunStretch);
        mRunAlerts.startSegment(RunAlerts::kRest, mRecord.raceM * 100u);
        if (event == Race::Event::None) {
            playLapDone();
        } else {
            sendUpdate(event, countdown);   // one event a message: this second's other one first
        }
        event = Race::Event::LapDone;
        countdown = 0;
    }

    // "Charge in this rest": checked once a rest, when the finish's Undo is
    // over, on a second with nothing else to show, with the screens on.
    if (event == Race::Event::None && mGuiStarted) {
        const int soc = mBatterySoc.isValid() ? static_cast<int>(mBatterySoc.get()) : -1;
        const Backyard::ChargePrompt p = mRace.chargePrompt(soc, mCharging);
        if (p != Backyard::ChargePrompt::None) {
            const bool now = p == Backyard::ChargePrompt::VeryLow;
            LOG_INFO("Charge in this rest: battery %d%%\n", soc);
            event = now ? Race::Event::ChargeNow : Race::Event::Charge;
            playCharge(now);
        }
    }

    if (mFitOpen) {
        sampleStretch(hr);
        mFit.addRecord(recordData(t, hr));
#ifdef BCKYRD_FIT_SIZE_TEST
        // Measurement build only: fill the file with a 24 hour race's records
        // (one a second), a burst each second, to time how long ending it takes.
        if (mFitFill < skFitFillRecords) {
            const uint32_t from = mKernel.sys.getTimeMs();
            const uint32_t n    = std::min<uint32_t>(skFitFillBurst, skFitFillRecords - mFitFill);
            for (uint32_t i = 0; i < n; ++i) {
                mFit.addRecord(recordData(t, hr));
            }
            mFitFill += n;
            LOG_INFO("FIT size test: %lu extra records (%lu ms for %lu)\n", static_cast<unsigned long>(mFitFill),
                     static_cast<unsigned long>(mKernel.sys.getTimeMs() - from), static_cast<unsigned long>(n));
        }
#endif
    }
    if (mRace.clock().phase() == Backyard::Phase::Run) {
        processRunAlerts();
    }

    sendUpdate(event, countdown);

    if (mRace.dirty() || t - mLastSaveUtc >= skSaveEverySec) {
        save(t);
    }
}

bool Service::inRace() const
{
    return mRace.active() && !mRace.clock().state().finished;
}

const Race::Setup& Service::setup() const
{
    return inRace() ? mRecord.setup : mSettings.race;
}

void Service::save(int64_t t)
{
    if (!mStore.save(mRecord)) {
        LOG_ERROR("Can't save the race state\n");
    }
    mRace.clearDirty();
    mLastSaveUtc = t;
}

uint16_t Service::localMinute(int64_t utc)
{
    const std::tm local = mTimeTracker.getLocalTime(static_cast<std::time_t>(utc));
    return static_cast<uint16_t>(local.tm_hour * 60 + local.tm_min);
}

// =============================================================================
// Messages from the screens
// =============================================================================

void Service::handleEvent(const CustomMessage::SettingsSave& event)
{
    const bool updCaps = mSettings.phoneNotifEn != event.settings.phoneNotifEn;
    mSettings = event.settings;
    RaceSettings::sanitize(mSettings.race);
    if (!mSettingsSerializer.save(mSettings)) {
        LOG_ERROR("Can't save the settings\n");
    }
    if (updCaps) {
        setCapabilities();
    }
}

void Service::handleEvent(const CustomMessage::RaceStart& event)
{
    if (inRace()) {
        return;
    }
    const int64_t t = now();
    // Start now: on the nearest whole minute, so the bells match the race
    // director's (pressed at 15:00:10, the race started at 15:00:00).
    int64_t startUtc = Backyard::snapToMinute(t);
    if (!event.now) {
        // The next time the watch shows that time: today, or else tomorrow.
        const std::tm local = mTimeTracker.getLocalTime(static_cast<std::time_t>(t));
        const int64_t nowSec  = local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
        int64_t       wait    = static_cast<int64_t>(event.minuteOfDay % (24 * 60)) * 60 - nowSec;
        if (wait <= 0) {
            wait += 24 * 3600;
        }
        startUtc = t + wait;
    }
    startRace(startUtc, t);
}

void Service::startRace(int64_t startUtc, int64_t t)
{
    Race::Setup s = mSettings.race;
    RaceSettings::applyWatchUnits(s, mWatchImperial);
    const std::tm day = mTimeTracker.getLocalTime(static_cast<std::time_t>(startUtc));

    mRace.begin(startUtc, s, t, static_cast<uint16_t>(day.tm_mday), static_cast<uint8_t>(day.tm_mon + 1));
    mHasEnded      = false;
    mOutUnseen     = false;
    mResumed       = false;
    mFitOpen       = false;
    mDistance.reset();
    mDistanceUsedM = 0;
    mRunStretch    = Stretch{};
    mNow           = Stretch{};
    mHrCounter.reset();
    mAltitudeCounter.reset();
    mBatterySoc.reset(skBatteryLogPeriodMs);
    mBatteryVoltage.reset(skBatteryLogPeriodMs);
    connectSensors();
    updateGps();

    LOG_INFO("Race set up: start %ld, every %u min, lap %lu m\n", static_cast<long>(startUtc),
             static_cast<unsigned>(s.yardMin), static_cast<unsigned long>(s.loopM));
    sendUpdate(Race::Event::Started);
    // A start now rings its bell at once.
    second(t);
}

void Service::handleCloseLap()
{
    if (!mRace.close(CloseBy::Button)) {
        return;
    }
    LOG_INFO("Lap %u finished\n", static_cast<unsigned>(mRace.clock().lap()));
    endStretch(mRunStretch);
    mRunAlerts.startSegment(RunAlerts::kRest, mRecord.raceM * 100u);
    playLapDone();
    sendUpdate(Race::Event::LapDone);
    save(now());
}

void Service::handleUndo()
{
    if (!mRace.undo()) {
        return;
    }
    LOG_INFO("Finish undone, lap %u\n", static_cast<unsigned>(mRace.clock().lap()));
    // The rest so far goes back into the run.
    mNow.hrSum   += mRunStretch.hrSum;
    mNow.hrCount += mRunStretch.hrCount;
    mNow.hrMax    = std::max(mNow.hrMax, mRunStretch.hrMax);
    mNow.speedMax = std::max(mNow.speedMax, mRunStretch.speedMax);
    mNow.ascent  += mRunStretch.ascent;
    mNow.descent += mRunStretch.descent;
    mRunStretch   = Stretch{};
    runStarts();
    playVibroPattern(Effect::STRONG_CLICK_100);
    sendUpdate(Race::Event::Undone);
    save(now());
}

void Service::handleStillIn()
{
    const uint32_t outLap = mRace.clock().outLap();
    if (!inRace() || !mRace.stillIn()) {
        return;
    }
    LOG_INFO("I'm still in: laps %u to %u count, lap %u is official\n", static_cast<unsigned>(outLap),
             static_cast<unsigned>(mRecord.lapCount), static_cast<unsigned>(mRace.clock().lap()));
    mOutUnseen = false;
    // Rising, short: the opposite of OUT.
    static const Note kIn[] = {{120, 100, 0, kC7}, {60, 0, 0, kC7}, {200, 100, 0, kG7}};
    cue(kIn, countOf(kIn), Effect::STRONG_CLICK_100, 2);
    sendUpdate(Race::Event::StillIn);
    save(now());
}

void Service::handleEvent(const CustomMessage::RaceEnd& event)
{
    if (!inRace()) {
        return;
    }
    if (event.discard) {
        discardRace();
    } else {
        endRace();
    }
}

void Service::endRace()
{
    const int64_t t = now();
    mRace.tick(t);
    mEnding = true;
    mRace.finish();
    mEnding = false;
    closeFit(mRace.clock().state().endUtc);

    mEnded    = mRace.summary();
    mHasEnded = true;
    mLastRace    = mEnded;
    mHasLastRace = true;
    if (!mLastStore.save(mEnded)) {
        LOG_ERROR("Can't save the last race\n");
    }
    // Kept, ended, so its lap list can still be read.
    save(t);
    LOG_INFO("Race ended: %u laps, %lu m\n", static_cast<unsigned>(mEnded.yards),
             static_cast<unsigned long>(mEnded.totalM));

    disconnectSensors();
    sendUpdate(Race::Event::Ended);
    sendSummary();
}

void Service::raceOver(const Backyard::TickResult& r)
{
    const Backyard::RaceClock& c = mRace.clock();
    LOG_INFO("Race length reached: lap %u %s\n", static_cast<unsigned>(c.lap()),
             c.closed() ? "finished" : "not finished");
    // Shown at once, while the race is saved below. An official finish is
    // FINISHED; the end bell catching the last lap is OUT, with only End
    // race. Running on unofficially, the summary follows with no moment.
    if (r.out) {
        playOut();
        sendUpdate(Race::Event::Out);
    } else if (c.closed() && !c.out()) {
        sendUpdate(Race::Event::Finished);
    }
    // The race is over: no "Race resumed", no OUT later. Without screens the
    // summary shows when they start.
    mResumed     = false;
    mOutUnseen   = false;
    mEndedUnseen = !mGuiStarted;
    endRace();
}

void Service::discardRace()
{
    if (mFitOpen) {
        mFit.discard();
        mFitOpen = false;
    }
    mRace.clear();
    mRace.clearDirty();
    mStore.remove();
    mHasEnded = false;
    LOG_INFO("Race discarded\n");
    disconnectSensors();
    sendUpdate(Race::Event::Discarded);
    sendSummary();
}

void Service::handleEvent(const CustomMessage::LapPageRequest& event)
{
    const bool inProgress = inRace() && mRace.clock().lap() > 0;
    const Race::Yard live = inProgress ? mRace.liveLap() : Race::Yard{};
    const uint16_t count  = Backyard::Record::pageCount(mRecord, inProgress);

    auto page = SDK::make_msg<CustomMessage::LapPage>(mKernel);
    if (page) {
        page->count = count;
        if (count > 0) {
            page->index = event.index < count ? event.index : static_cast<uint16_t>(count - 1);
            page->yard  = Backyard::Record::page(mRecord, page->index, live);
        }
        page.send();
    }
}

void Service::runStarts()
{
    mRunAlerts.configure(mSettings.runAlerts);
    mRunAlerts.startSegment(RunAlerts::kFreeRun, mRecord.raceM * 100u);
}

// =============================================================================
// To the screens
// =============================================================================

Race::Live Service::live()
{
    const Backyard::RaceClock& c = mRace.clock();
    const Race::Setup&         s = setup();

    Race::Live l;
    l.phase      = toView(c.phase());
    l.yard       = static_cast<uint16_t>(c.lap());
    l.secLeft    = c.secLeft();
    l.yardSec    = c.yardSec();
    l.runSec     = c.runSec();
    l.restSec    = c.restSec();
    l.distM      = mRace.lapDistM();
    l.hr         = currentHr();
    l.lapHr      = Backyard::Record::lapAvgHr(mRecord);
    // Off with GPS Off, and while the receiver is off in a rest.
    l.gps        = !s.gps || !mGpsOn ? Race::Gps::Off : (mGps.fix ? Race::Gps::Fix : Race::Gps::Searching);
    l.unofficial = c.out();
    l.undoSec    = static_cast<uint8_t>(std::min<uint32_t>(c.undoLeft(), 255u));
    l.h12        = mTimeFormat12h;
    // The record counts a lap when the next bell ends it; in REST the lap is
    // already finished, so it counts now (unless running on after OUT).
    l.yardsDone  = static_cast<uint16_t>(mRecord.yards
                   + ((c.phase() == Backyard::Phase::Rest && !c.out()) ? 1u : 0u));
    l.lapsKept   = mRecord.lapCount;
    l.raceSec    = c.raceSec();
    l.raceM      = mRecord.raceM;
    l.startMin   = c.active() ? localMinute(c.startUtc()) : 0;
    l.bellMin    = c.active() ? localMinute(c.nextBellUtc()) : 0;
    l.lastLap    = static_cast<uint16_t>(std::min<uint32_t>(c.lastLap(), 0xFFFFu));

    // Pace now, as the Run alerts see it, with a fix only.
    const float speed = mSpeedFilter.getSpeed();
    if (s.gps && mGps.fix && mSpeedFilter.isValid() && speed > 0.5f) {
        l.paceSkm = static_cast<uint32_t>(std::lround(1000.0f / speed));
    }
    // The pace that still finishes the lap before the bell.
    if (c.phase() == Backyard::Phase::Run && s.loopM > l.distM && l.secLeft > 0) {
        l.needSkm = static_cast<uint32_t>(static_cast<uint64_t>(l.secLeft) * 1000u / (s.loopM - l.distM));
    }
    return l;
}

void Service::sendUpdate(Race::Event event, uint32_t countdown)
{
    if (!mGuiStarted) {
        return;
    }
    auto msg = SDK::make_msg<CustomMessage::RaceUpdate>(mKernel);
    if (msg) {
        msg->active    = inRace();
        msg->live      = live();
        msg->event     = static_cast<uint8_t>(event);
        msg->countdown = static_cast<uint8_t>(countdown);
        msg.send();
    }
}

void Service::sendSummary()
{
    if (!mGuiStarted) {
        return;
    }
    auto msg = SDK::make_msg<CustomMessage::RaceSummary>(mKernel);
    if (msg) {
        msg->summary     = mHasEnded ? mEnded : Race::Summary{};
        msg->lastRace    = mLastRace;
        msg->hasLastRace = mHasLastRace;
        // The ended race's laps stay in the file until the next race starts.
        msg->lastLaps    = !inRace() && mRecord.clock.finished ? mRecord.lapCount : 0;
        msg.send();
    }
}

void Service::sendSettings()
{
    uint8_t thresholds[CustomMessage::kHrThresholdsCount];
    std::memcpy(thresholds, CustomMessage::kHrThresholdsDefault, sizeof(thresholds));

    if (auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel)) {
        if (msg.send(100) && msg.ok()) {
            mWatchImperial = msg->imperialUnits;
            mTimeFormat12h = msg->timeFormat;
            uint8_t count  = msg->heartRateCount;
            if (count > CustomMessage::kHrThresholdsCount) {
                count = CustomMessage::kHrThresholdsCount;
            }
            if (count > 0) {
                uint8_t i = 0;
                for (; i < count; ++i) {
                    thresholds[i] = msg->heartRateTh[i];
                }
                for (; i < CustomMessage::kHrThresholdsCount; ++i) {
                    thresholds[i] = static_cast<uint8_t>(thresholds[i - 1] + 20);
                }
            }
        }
    }
    std::memcpy(mHrThresholds, thresholds, sizeof(mHrThresholds));

    // The units the screens show: the runner's choice once made, else the watch's.
    Settings shown = mSettings;
    RaceSettings::applyWatchUnits(shown.race, mWatchImperial);
    SDK::send_msg<CustomMessage::SettingsUpd>(mKernel, shown, mWatchImperial, mTimeFormat12h, thresholds,
                                              CustomMessage::kHrThresholdsCount);
}

// =============================================================================
// Lifecycle
// =============================================================================

void Service::onStartGUI()
{
    mGuiStarted = true;
    setCapabilities();
    requestAccessoryPrepare();
    updateGps();
    mSensorWristMotion.connect();

    sendSettings();
    sendSummary();
    SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));
    SDK::send_msg<CustomMessage::GpsFix>(mKernel, mGps.fix);
    mPrevFix = mGps.fix;

    if (mResumed) {
        mResumed = false;
        sendUpdate(Race::Event::Resumed);
    }
    if (mOutUnseen) {
        mOutUnseen = false;
        sendUpdate(Race::Event::Out);
    }
    if (mEndedUnseen) {
        // The race ended (race length) while the screens were off: its summary.
        mEndedUnseen = false;
        sendUpdate(Race::Event::Ended);
    }
    sendUpdate(Race::Event::None);
}

void Service::onStopGUI()
{
    mGuiStarted = false;
    requestAccessoryRelease();
    mSensorWristMotion.disconnect();
    updateGps();
}

void Service::onKernelStop()
{
    // The race goes on: its state is saved, and this FIT file is closed with
    // the lap in progress as it stands. The next open picks the race up and
    // starts a new FIT file. The race file first: the kernel allows 10 s,
    // and closing the FIT file takes a good part of it.
    if (inRace()) {
        const int64_t t = now();
        mRace.tick(t);
        save(t);
        closeFitPart(t);
    }
    disconnectSensors();
    setGps(false);
}

void Service::updateGps()
{
    setGps(inRace() ? mRace.wantsGps() : mGuiStarted && mSettings.race.gps);
}

void Service::setGps(bool on)
{
    if (on) {
        if (!mGpsOn) {
            // A fresh start for the distance: the first position only
            // anchors, so nothing walked while the receiver was off counts.
            mDistance.reset();
            mDistanceUsedM = 0;
            LOG_INFO("GPS on, lap %u\n", static_cast<unsigned>(mRace.clock().lap()));
        }
        if (!mSensorGpsLocation.isConnected()) { mSensorGpsLocation.connect(); }
        if (!mSensorGpsSpeed.isConnected())    { mSensorGpsSpeed.connect(); }
    } else if (mGpsOn || mSensorGpsLocation.isConnected() || mSensorGpsSpeed.isConnected()) {
        // Both streams: the kernel stops the chip when neither is connected.
        mSensorGpsLocation.disconnect();
        mSensorGpsSpeed.disconnect();
        mGps.fix       = false;
        mGpsSpeedValid = false;
        if (mGpsOn) {
            LOG_INFO("GPS off, lap %u\n", static_cast<unsigned>(mRace.clock().lap()));
        }
    }
    mGpsOn = on;
}

void Service::connectSensors()
{
    if (!mSensorBatteryLevel.isConnected())    { mSensorBatteryLevel.connect(); }
    if (!mSensorBatteryMetrics.isConnected())  { mSensorBatteryMetrics.connect(); }
    if (!mSensorBatteryCharging.isConnected()) { mSensorBatteryCharging.connect(); }
    if (!mSensorPressure.isConnected())       { mSensorPressure.connect(); }
    if (!mSensorHr.isConnected())             { mSensorHr.connect(); }
    if (!mSensorFusion.isConnected())         { mSensorFusion.connect(); }
    if (!mSensorRunningCadence.isConnected()) { mSensorRunningCadence.connect(); }
    mSensorsConnected = true;
}

void Service::disconnectSensors()
{
    if (!mSensorsConnected) {
        return;
    }
    mSensorFusion.disconnect();
    mSensorRunningCadence.disconnect();
    mSensorHr.disconnect();
    mSensorPressure.disconnect();
    mSensorBatteryLevel.disconnect();
    mSensorBatteryMetrics.disconnect();
    mSensorBatteryCharging.disconnect();
    mCharging         = false;
    mSensorsConnected = false;
}

void Service::handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data)
{
    if (mSensorGpsLocation.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsLocation parser(data[0]);
        if (parser.isDataValid()) {
            mGps.fix = parser.isCoordinatesValid();
            if (mGps.fix) {
                float altitude = 0.0f;
                parser.getCoordinates(mGps.latitude, mGps.longitude, altitude);
                mGpsPosFresh = true;
                if (!mFirstFixLogged) {
                    // Once a run, to about 100 m: when the fix came, and roughly where
                    // (a test can start its injected track there). Whole numbers, as
                    // the watch's printf has no floats.
                    mFirstFixLogged = true;
                    const long lat = std::lround(std::fabs(mGps.latitude) * 1000.0);
                    const long lon = std::lround(std::fabs(mGps.longitude) * 1000.0);
                    LOG_INFO("First GPS fix near %s%ld.%03ld, %s%ld.%03ld\n", mGps.latitude < 0 ? "-" : "",
                             lat / 1000, lat % 1000, mGps.longitude < 0 ? "-" : "", lon / 1000, lon % 1000);
                }
                // Race distance: filtered positions only, and only with GPS on.
                if (inRace() && setup().gps) {
                    mDistance.add(mGps.latitude, mGps.longitude, parser.getTimestamp());
                }
            }
        }
    } else if (mSensorGpsSpeed.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsSpeed parser(data[0]);
        if (parser.isDataValid()) {
            mGpsSpeedMs    = parser.getSpeed();
            mGpsSpeedValid = parser.isSpeedValid();
            mGpsSpeedFresh = true;
        }
    } else if (mSensorPressure.matchesDriver(handle)) {
        SDK::SensorDataParser::Pressure parser(data[0]);
        if (parser.isDataValid()) {
            if (!mAltitudeCounter.isValid()) {
                mSeaLevelPressure = parser.getP0();
            }
            const float altitude = parser.getAltitude(parser.getPressure(), mSeaLevelPressure);
            mAltitudeCounter.add(mAltitudeFilter.execute(altitude));
        }
    } else if (mSensorHr.matchesDriver(handle)) {
        SDK::SensorDataParser::HeartRateEx parser(data[0]);
        if (parser.isDataValid()) {
            mHrCounter.add(parser.getBpm());
            mHrTrust       = parser.getTrustLevel();
            mHrSampled     = true;
            mHrSampleMs    = mKernel.sys.getTimeMs();
            mHrSource      = static_cast<uint8_t>(parser.getSource());
            mHrOpticalBpm  = static_cast<uint8_t>(parser.getOpticalBpm());
            mHrExternalBpm = static_cast<uint8_t>(parser.getExternalBpm());
        }
    } else if (mSensorBatteryLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel parser(data[0]);
        if (parser.isDataValid()) {
            mBatterySoc.set(parser.getCharge());
        }
    } else if (mSensorBatteryMetrics.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryMetrics parser(data[0]);
        if (parser.isDataValid()) {
            mBatteryVoltage.set(parser.getVoltage());
#ifdef BCKYRD_TEST_YARDS
            mBatteryAvgMa = parser.getAverageCurrent();
#endif
        }
    } else if (mSensorBatteryCharging.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryCharging parser(data[0]);
        if (parser.isDataValid()) {
            // On a charger, charging or already full: no "Charge in this rest".
            mCharging = parser.isUsbConnected() || parser.isCharging();
        }
    } else if (mSensorWristMotion.matchesDriver(handle)) {
        SDK::SensorDataParser::WristMotion parser(data[0]);
        if (parser.isDataValid()) {
            backlightOn();
        }
    } else if (mSensorRunningCadence.matchesDriver(handle)) {
        SDK::SensorDataParser::RunningCadence parser(data[0]);
        if (parser.isDataValid()) {
            mCadence.cadenceSpm   = parser.getCadenceSpm();
            mCadence.cadenceValid = parser.isCadenceValid();
        }
    } else if (mSensorFusion.matchesDriver(handle)) {
        static constexpr uint16_t kBatchSize = 10u;
        TiltImuSample batch[kBatchSize];
        uint16_t      batchLen = 0;
        for (uint16_t i = 0; i < data.size(); i++) {
            SDK::SensorDataParser::FusionRaw parser(data[i]);
            if (parser.isDataValid()) {
                SDK::SensorDataParser::FusionRaw::Data sample{};
                parser.getData(sample);
                batch[batchLen].ayLsb       = sample.accel.y;
                batch[batchLen].azLsb       = sample.accel.z;
                batch[batchLen].gxLsb       = sample.gyro.x;
                batch[batchLen].timestampMs = parser.getTimestamp();
                if (++batchLen == kBatchSize) {
                    mWristTiltDetector.addBatch(batch, kBatchSize);
                    batchLen = 0;
                }
            }
        }
        if (batchLen > 0u) {
            mWristTiltDetector.addBatch(batch, batchLen);
        }
    }
}

void Service::onWristTilt(uint32_t /*timestampMs*/)
{
    backlightOn();
}

// =============================================================================
// FIT: one file per stretch of the race the watch ran without a stop, a lap
// for each lap's run and one for its rest
// =============================================================================

void Service::openFit(int64_t startUtc)
{
    ActivityWriter::AppInfo info{};
    info.timestamp  = static_cast<std::time_t>(startUtc);
    info.appVersion = SDK::ParseVersion(BUILD_VERSION).u32;
    info.devID      = DEV_ID;
    info.appID      = APP_ID;
    mFit.start(info);

    mFitOpen      = true;
    mPartStartUtc = startUtc;
    mPartStartM   = mRecord.raceM;
    mPart         = Stretch{};
    mRunStretch   = Stretch{};
    mNow          = Stretch{};
    mAltitudeCounter.reset();
    ++mRecord.fitParts;
    LOG_INFO("FIT file %u started\n", static_cast<unsigned>(mRecord.fitParts));
}

void Service::sampleStretch(uint16_t hr)
{
    const float speed = mSpeedFilter.hasCurrentSample() ? mSpeedFilter.getInstantSpeed() : 0.0f;
    for (Stretch* s : {&mNow, &mPart}) {
        if (hr > 0) {
            s->hrSum += hr;
            ++s->hrCount;
            s->hrMax = std::max(s->hrMax, hr);
        }
        s->speedMax = std::max(s->speedMax, speed);
    }
}

void Service::endStretch(Stretch& into)
{
    into           = mNow;
    into.ascent    = mAltitudeCounter.getLapAscent();
    into.descent   = mAltitudeCounter.getLapDescent();
    mAltitudeCounter.resetLap();
    mNow = Stretch{};
}

void Service::onLapEnded(const Backyard::LapEnd& lap)
{
    // Called by the race at a bell, or at the end. Without a file open (a
    // bell while the watch was off) there is nothing to write: that time is
    // not in any file.
    Stretch last;
    endStretch(last);
    const bool    closed = lap.closedUtc >= 0;
    const Stretch run    = closed ? mRunStretch : last;
    const Stretch rest   = closed ? last : Stretch{};
    mRunStretch = Stretch{};
    if (mFitOpen) {
        writeLaps(lap, run, rest);
    }
}

void Service::writeLaps(const Backyard::LapEnd& lap, const Stretch& run, const Stretch& rest)
{
    using SDK::Fit::Intensity;
    using SDK::Fit::LapTrigger;

    const bool closed = lap.closedUtc >= 0;
    const LapTrigger runEnd = mEnding && !closed     ? LapTrigger::SessionEnd
                            : !closed                ? LapTrigger::Time      // the bell caught it
                            : (lap.record.flags & Backyard::LapRecord::kAuto) ? LapTrigger::Distance
                                                                              : LapTrigger::Manual;
    const int64_t  runTo  = closed ? lap.closedUtc : lap.endUtc;
    const uint32_t fromM  = std::max(lap.startM, mPartStartM);
    addFitLap(lap.startUtc, runTo, lap.closeM > fromM ? lap.closeM - fromM : 0, run, Intensity::Active, runEnd);

    if (closed) {
        const uint32_t restFromM = std::max(lap.closeM, mPartStartM);
        addFitLap(lap.closedUtc, lap.endUtc, lap.endM > restFromM ? lap.endM - restFromM : 0, rest,
                  Intensity::Rest, mEnding ? LapTrigger::SessionEnd : LapTrigger::Time);
    }
}

void Service::addFitLap(int64_t fromUtc, int64_t toUtc, uint32_t metres, const Stretch& s,
                        SDK::Fit::Intensity intensity, SDK::Fit::LapTrigger trigger)
{
    // Only what this file covers.
    fromUtc = std::max(fromUtc, mPartStartUtc);
    if (toUtc <= fromUtc) {
        return;
    }
    const float sec = static_cast<float>(toUtc - fromUtc);

    ActivityWriter::LapData fitLap{};
    fitLap.timestamp = static_cast<std::time_t>(toUtc);
    fitLap.timeStart = static_cast<std::time_t>(fromUtc);
    fitLap.duration  = sec;
    fitLap.elapsed   = sec;
    fitLap.distance  = static_cast<float>(metres);
    fitLap.speedAvg  = static_cast<float>(metres) / sec;
    fitLap.speedMax  = s.speedMax;
    fitLap.hrAvg     = s.hrCount > 0 ? static_cast<float>(s.hrSum) / static_cast<float>(s.hrCount) : 0.0f;
    fitLap.hrMax     = s.hrMax;
    fitLap.ascent    = s.ascent;
    fitLap.descent   = s.descent;
    fitLap.intensity = intensity;
    fitLap.trigger   = trigger;
    mFit.addLap(fitLap);
}

void Service::closeFitPart(int64_t endUtc)
{
    if (!mFitOpen) {
        return;
    }
    // The lap in progress, as it stands now, without ending it in the race.
    const Backyard::RaceClock& c = mRace.clock();
    if (c.lap() > 0) {
        Backyard::LapEnd lap;
        lap.lap       = c.lap();
        lap.startUtc  = c.bellUtc(c.lap() - 1);
        lap.closedUtc = c.state().closedUtc;
        lap.endUtc    = endUtc;
        lap.startM    = mRecord.cur.startM;
        lap.endM      = mRecord.raceM;
        lap.closeM    = lap.closedUtc >= 0 ? mRecord.cur.closeM : lap.endM;

        Stretch last;
        endStretch(last);
        const bool closed = lap.closedUtc >= 0;
        mEnding = true;
        writeLaps(lap, closed ? mRunStretch : last, closed ? last : Stretch{});
        mEnding = false;
    }
    closeFit(endUtc);
}

void Service::closeFit(int64_t endUtc)
{
    if (!mFitOpen) {
        return;
    }
    mFitOpen = false;
    mFit.pause(static_cast<std::time_t>(endUtc));

    const uint32_t metres = mRecord.raceM > mPartStartM ? mRecord.raceM - mPartStartM : 0;
    const int64_t  sec    = endUtc > mPartStartUtc ? endUtc - mPartStartUtc : 0;

    ActivityWriter::TrackData track{};
    track.timestamp = static_cast<std::time_t>(endUtc);
    track.timeStart = static_cast<std::time_t>(mPartStartUtc);
    track.duration  = static_cast<std::time_t>(sec);
    track.elapsed   = static_cast<std::time_t>(sec);
    track.distance  = static_cast<float>(metres);
    track.speedAvg  = sec > 0 ? static_cast<float>(metres) / static_cast<float>(sec) : 0.0f;
    track.speedMax  = mPart.speedMax;
    track.hrAvg     = mPart.hrCount > 0 ? static_cast<float>(mPart.hrSum) / static_cast<float>(mPart.hrCount) : 0.0f;
    track.hrMax     = mPart.hrMax;
    track.ascent    = mAltitudeCounter.getAscent();
    track.descent   = mAltitudeCounter.getDescent();

    // A kernel stop allows 10 s for this: the time is logged to keep an eye on it.
    const uint32_t from = mKernel.sys.getTimeMs();
    if (mFit.stop(track)) {
        LOG_INFO("FIT file saved in %lu ms\n", static_cast<unsigned long>(mKernel.sys.getTimeMs() - from));
        notifyNewActivity();
    } else {
        LOG_ERROR("FIT file save failed\n");
    }
}

ActivityWriter::RecordData Service::recordData(int64_t t, uint16_t hr)
{
    using Field = ActivityWriter::RecordData::Field;
    ActivityWriter::RecordData rec{};
    rec.timestamp = static_cast<std::time_t>(t);

    rec.set(Field::COORDS, mGps.fix);
    rec.latitude  = mGps.latitude;
    rec.longitude = mGps.longitude;

    rec.set(Field::SPEED, mSpeedFilter.hasCurrentSample());
    rec.speed = mSpeedFilter.getInstantSpeed();

    rec.set(Field::ALTITUDE, mAltitudeCounter.isValid());
    rec.altitude = mAltitudeCounter.getCurrent();

    rec.set(Field::HEART_RATE, hr > 0);
    rec.heartRate     = static_cast<float>(hr);
    rec.hrSource      = hr > 0 ? mHrSource : 0;
    rec.hrOpticalBpm  = mHrOpticalBpm;
    rec.hrExternalBpm = mHrExternalBpm;

    const bool socReady  = mBatterySoc.isDue();
    const bool voltReady = mBatteryVoltage.isDue();
    const bool battery   = socReady && voltReady;
    if (battery) {
        mBatterySoc.consume();
        mBatteryVoltage.consume();
    }
    rec.set(Field::BATTERY, battery);
    rec.batteryLevel   = static_cast<uint8_t>(mBatterySoc.get());
    rec.batteryVoltage = static_cast<uint16_t>(mBatteryVoltage.get() * 1000);

    rec.set(Field::CADENCE, mCadence.cadenceValid);
    rec.cadenceSpm = mCadence.cadenceSpm;
    return rec;
}

// =============================================================================
// Heart rate
// =============================================================================

bool Service::hasTrustedHr() const
{
    return mHrCounter.getCurrent() > 20 && mHrTrust >= 1 && mHrTrust <= 3;
}

bool Service::hasFreshTrustedHr() const
{
    return hasTrustedHr() && mHrSampled
        && SDK::Timer::elapsed(mKernel.sys.getTimeMs(), mHrSampleMs) < skHrFreshMs;
}

uint16_t Service::currentHr() const
{
    return hasFreshTrustedHr() ? static_cast<uint16_t>(std::lround(mHrCounter.getCurrent())) : 0;
}

// =============================================================================
// Run alerts: in a lap's run only, never near a bell
// =============================================================================

void Service::processRunAlerts()
{
    RunAlerts::Input in;
    in.speedMps   = mSpeedFilter.getSpeed();
    in.speedValid = mSpeedFilter.isValid() && mGps.fix && setup().gps;
    in.distanceCm = mRecord.raceM * 100u;
    in.hrBpm      = static_cast<float>(currentHr());
    in.hrValid    = hasFreshTrustedHr();

    const bool quiet = mBuzzClock.quiet(mKernel.sys.getTimeMs()) || mRace.clock().secLeft() <= skAlertsQuietSec;
    playRunAlert(mRunAlerts.tick(in, quiet));
}

void Service::playRunAlert(const RunAlerts::Alert& alert)
{
    const RunAlerts::Feedback fb = RunAlerts::feedback(alert.kind);
    if (fb.sound != SDK::Workout::ZoneAlerts::Alert::None) {
        playZoneAlert(fb.sound);
    }
    if (fb.tap) {
        playVibroPattern(Effect::STRONG_CLICK_100);
    }
    if (fb.message) {
        LOG_INFO("Run alert %u: %.4f\n", static_cast<unsigned>(fb.kind), alert.value);
        SDK::send_msg<CustomMessage::RunAlert>(mKernel, fb.kind, alert.value);
    }
}

void Service::playZoneAlert(SDK::Workout::ZoneAlerts::Alert alert)
{
    // RunLVGL's patterns: too slow is long and falls from C7 to C6 twice, too
    // fast is short and rises from C8 to C9 twice.
    static constexpr uint16_t kC9 = 8372;
    static const Note kBelow[] = {
        {300, 100, 0, kC7}, {150, 0, 0, kC7}, {300, 100, 0, kC6}, {150, 0, 0, kC6},
        {300, 100, 0, kC7}, {150, 0, 0, kC7}, {300, 100, 0, kC6},
    };
    static const Note kAbove[] = {
        {80, 100, 0, kC8}, {80, 0, 0, kC8}, {80, 100, 0, kC9}, {80, 0, 0, kC9},
        {80, 100, 0, kC8}, {80, 0, 0, kC8}, {80, 100, 0, kC9},
    };
    backlightOn();
    switch (alert) {
    case SDK::Workout::ZoneAlerts::Alert::Above:
        playBuzzerNotes(kAbove, countOf(kAbove));
        playVibroPattern(Effect::DOUBLE_CLICK_100);
        break;
    case SDK::Workout::ZoneAlerts::Alert::Below:
        playBuzzerNotes(kBelow, countOf(kBelow));
        playVibroPattern(Effect::ALERT_750MS_100);
        break;
    default:
        break;
    }
}

// =============================================================================
// The race's cues: each its own pattern, so a runner knows which without
// looking. Sound and Vibration (the race settings) each switch their half off.
// =============================================================================

void Service::cue(const Note notes[], uint8_t count, Effect effect, uint8_t vibrations, uint16_t vibroGapMs)
{
    const Race::Setup& s = setup();
    backlightOn();
    // Even with Sound off, nothing else starts over this cue.
    mBuzzClock.started(mKernel.sys.getTimeMs());
    if (s.sound && count > 0) {
        playBuzzerNotes(notes, count);
    }
    if (s.vibration && vibrations > 0) {
        playVibroPattern(effect, vibrations, vibroGapMs);
    }
}

void Service::playWarning(Warning warning, uint32_t countdown)
{
    // 5 minutes: two mid beeps. 1 minute: three higher, quicker beeps.
    // The last 3 seconds: a short high tick each.
    static const Note kFive[] = {{200, 100, 0, kC7}, {150, 0, 0, kC7}, {200, 100, 0, kC7}};
    static const Note kOne[]  = {{150, 100, 0, kE7}, {100, 0, 0, kE7}, {150, 100, 0, kE7},
                                 {100, 0, 0, kE7}, {150, 100, 0, kE7}};
    static const Note kTick[] = {{80, 100, 0, kC8}};

    switch (warning) {
    case Warning::FiveMin:
        cue(kFive, countOf(kFive), Effect::ALERT_750MS_100, 1);
        break;
    case Warning::OneMin:
        cue(kOne, countOf(kOne), Effect::ALERT_750MS_100, 2, 250);
        break;
    case Warning::Countdown:
        if (countdown >= 1 && countdown <= 3) {
            cue(kTick, countOf(kTick), Effect::SHARP_CLICK_100, 1);
        }
        break;
    default:
        break;
    }
}

void Service::playGo()
{
    // One long high tone.
    static const Note kGo[] = {{800, 100, 0, kC8}};
    cue(kGo, countOf(kGo), Effect::ALERT_1000MS_100, 1);
}

void Service::playOut()
{
    // Long, falling, twice: nothing else sounds like it.
    static const Note kOut[] = {
        {400, 100, 0, kC7}, {100, 0, 0, kC7}, {400, 100, 0, kC6}, {100, 0, 0, kC6},
        {400, 100, 0, kC7}, {100, 0, 0, kC7}, {400, 100, 0, kC6},
    };
    cue(kOut, countOf(kOut), Effect::STRONG_BUZZ_100, 3, 300);
}

void Service::playLapDone()
{
    static const Note kDone[] = {{120, 100, 0, kG7}};
    cue(kDone, countOf(kDone), Effect::STRONG_CLICK_100, 1);
}

void Service::playCharge(bool now)
{
    // Rising: under 40% twice, under 20% three times with a longer buzz.
    static const Note kLow[] = {{150, 100, 0, kC7}, {80, 0, 0, kC7}, {150, 100, 0, kG7}, {250, 0, 0, kG7},
                                {150, 100, 0, kC7}, {80, 0, 0, kC7}, {150, 100, 0, kG7}};
    // (The buzzer takes 10 notes at most.)
    static const Note kNow[] = {{150, 100, 0, kC7}, {60, 0, 0, kC7}, {150, 100, 0, kE7}, {60, 0, 0, kE7},
                                {250, 100, 0, kG7}, {250, 0, 0, kG7}, {150, 100, 0, kC7}, {60, 0, 0, kC7},
                                {150, 100, 0, kE7}, {250, 100, 0, kG7}};
    static_assert(sizeof(kNow) / sizeof(kNow[0]) <= SDK::Message::RequestBuzzerPlay::skMaxNotes, "one message");
    if (now) {
        cue(kNow, countOf(kNow), Effect::ALERT_750MS_100, 3, 300);
    } else {
        cue(kLow, countOf(kLow), Effect::ALERT_750MS_100, 2, 300);
    }
}

// =============================================================================
// Kernel requests
// =============================================================================

void Service::setCapabilities()
{
    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestSetCapabilities>();
    if (msg) {
        msg->enPhoneNotification = mSettings.phoneNotifEn;
        msg->enUsbChargingScreen = false;
        msg->enMusicControl      = true;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryPrepare()
{
    auto* msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestPrepare>();
    if (msg) {
        msg->kinds = SDK::Accessory::Kind::HRM;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryRelease()
{
    // Not while racing: a strap stays connected for the FIT file.
    if (inRace()) {
        return;
    }
    auto* msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestRelease>();
    if (msg) {
        msg->kinds = 0;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::notifyNewActivity()
{
    auto* msg = mKernel.comm.allocateMessage<SDK::Message::CommandAppNewActivity>();
    if (msg) {
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::backlightOn(uint32_t timeoutMs)
{
    auto bl = SDK::make_msg<SDK::Message::RequestBacklightSet>(mKernel);
    if (bl) {
        bl->brightness       = 100;
        bl->autoOffTimeoutMs = timeoutMs;
        bl.send();
    }
}

void Service::playBuzzerNotes(const Note notes[], uint8_t count)
{
    if (count > SDK::Message::RequestBuzzerPlay::skMaxNotes) {
        count = SDK::Message::RequestBuzzerPlay::skMaxNotes;
    }
    mBuzzClock.started(mKernel.sys.getTimeMs());

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg) {
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[i] = notes[i];
        }
        msg->notesCount = count;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::playVibroPattern(Effect effect, uint8_t count, uint16_t silenceMs)
{
    if (count == 0) {
        return;
    }
    const uint8_t maxCount = (SDK::Message::RequestVibroPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }
    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestVibroPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].effect = static_cast<uint8_t>(effect);
            msg->notes[n].pause  = 0;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].effect = static_cast<uint8_t>(Effect::NO_EFFECT);
                msg->notes[n].pause  = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}
