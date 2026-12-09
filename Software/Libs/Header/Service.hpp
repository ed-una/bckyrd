/**
 ******************************************************************************
 * @file    Service.hpp
 * @brief   BCKYRD's service: the race clock, the sensors, the warnings and
 *          the FIT file. The screens only show what it sends.
 *
 * The race itself (bells, laps, OUT, the lap list) is Backyard::RaceSession,
 * pure C++ with its own host tests. This class feeds it the time, the GPS
 * distance and the heart rate once a second, plays the warnings it reports,
 * writes the FIT laps it hands back, and saves the race state file so a
 * restart picks the race up again.
 *
 * The Service is constructed in static storage (see the SDK's service entry
 * point), so its members (the race record is about 5 KB) are not on a stack.
 ******************************************************************************
 */

#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <ctime>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/Metrics/MonotonicTime.hpp"
#include "SDK/Metrics/VariableCounter.hpp"
#include "SDK/Metrics/GpsSpeedFilter.hpp"
#include "SDK/Metrics/DeltaCounter.hpp"
#include "SDK/Metrics/ThrottledSample.hpp"
#include "SDK/Filters/SimpleLPF.hpp"
#include "SDK/Messages/CommandMessages.hpp"

#include "ActivityWriter.hpp"
#include "Commands.hpp"
#include "DistanceFilter.hpp"
#include "RaceClock.hpp"
#include "RaceRecord.hpp"
#include "RaceSession.hpp"
#include "RunAlerts.hpp"
#include "SettingsSerializer.hpp"
#include "WristTiltDetector.hpp"

class Service : public WristTiltDetector::IListener, private Backyard::IRaceSink
{
public:
    explicit Service(SDK::Kernel& kernel);
    virtual ~Service();

    void run();

private:
    // -- Constants ------------------------------------------------------------

    static constexpr uint32_t skBacklightTimeout   = 5000;
    static constexpr uint32_t skSamplePeriod       = 1000;
    static constexpr uint32_t skSampleLatency      = 1000;
    /// A heart rate older than this no longer counts.
    static constexpr uint32_t skHrFreshMs          = 10000;
    static constexpr uint32_t skBatteryLogPeriodMs = 5 * 60 * 1000;
    static constexpr float    skFusionSampleRateHz = 100.0f;
    /// The race state file is saved at every change, and this often anyway.
    static constexpr int64_t  skSaveEverySec       = 60;
    /// No range alert this close to a bell: the bell's own warnings come first.
    static constexpr uint32_t skAlertsQuietSec     = 15;
#ifdef BCKYRD_TEST_YARDS
    /// Test build: the battery's average current goes in the log this often.
    static constexpr uint32_t skBatteryLogMs       = 30 * 1000;
#endif
#ifdef BCKYRD_FIT_SIZE_TEST
    /// Measurement build only: a 24 hour race's records, written in bursts.
    static constexpr uint32_t skFitFillRecords     = 24u * 3600u;
    static constexpr uint32_t skFitFillBurst       = 1000;
#endif

    /// The live-speed filter, as RunLVGL: 1 Hz ticks, the receiver already
    /// averages over 10 s.
    static constexpr std::size_t skSpeedSmoothTicks = 2;
    static constexpr std::size_t skSpeedScaleTau    = 180;
    static constexpr std::size_t skSpeedChordTicks  = 2;

    // -- Infrastructure -------------------------------------------------------

    SDK::Kernel& mKernel;
    bool         mGuiStarted = false;

    // -- Settings ---------------------------------------------------------------

    Settings           mSettings;
    SettingsSerializer mSettingsSerializer;
    bool               mWatchImperial = false;
    bool               mTimeFormat12h = false;
    uint8_t            mHrThresholds[CustomMessage::kHrThresholdsCount] = {};

    // -- The race ---------------------------------------------------------------

    Backyard::RaceRecord    mRecord;       ///< about 5 KB
    Backyard::RaceSession   mRace;
    Backyard::RaceStore     mStore;        ///< race.bin: the race, kept after it ends for its lap list
    Backyard::LastRaceStore mLastStore;    ///< last.bin: the last race's totals, for Home
    Backyard::RaceTime      mTime;
    Backyard::DistanceFilter mDistance;
    uint32_t                mDistanceUsedM = 0;   ///< filter metres already given to the race
    Race::Summary           mLastRace;
    bool                    mHasLastRace   = false;
    Race::Summary           mEnded;              ///< the race just ended
    bool                    mHasEnded      = false;
    bool                    mResumed       = false;  ///< picked up from the file at start: tell the screens once
    bool                    mOutUnseen     = false;  ///< went OUT while the screens were not running
    bool                    mEndedUnseen   = false;  ///< the race ended by itself (race length) while the screens were not running
    int64_t                 mLastSaveUtc   = 0;
    int64_t                 mLastTickUtc   = 0;

    // -- The FIT file ---------------------------------------------------------------

    /// What one stretch (a lap's run or its rest) adds to its FIT lap.
    struct Stretch {
        uint32_t hrSum    = 0;
        uint32_t hrCount  = 0;
        uint16_t hrMax    = 0;
        float    speedMax = 0.0f;
        float    ascent   = 0.0f;
        float    descent  = 0.0f;
    };

    ActivityWriter mFit;
    bool           mFitOpen      = false;
#ifdef BCKYRD_FIT_SIZE_TEST
    uint32_t       mFitFill      = 0;       ///< extra records written so far
#endif
    bool           mEnding       = false;   ///< the laps going in now end the race (or this file)
    int64_t        mPartStartUtc = 0;       ///< this FIT file's start
    uint32_t       mPartStartM   = 0;       ///< the race metres at its start
    Stretch        mPart;                   ///< the whole file
    Stretch        mRunStretch;             ///< the lap's run, kept from its finish to the bell
    Stretch        mNow;                    ///< the stretch in progress

    // -- Sensors ------------------------------------------------------------------

    SDK::Sensor::Connection mSensorGpsLocation;
    SDK::Sensor::Connection mSensorGpsSpeed;
    SDK::Sensor::Connection mSensorPressure;
    SDK::Sensor::Connection mSensorHr;
    SDK::Sensor::Connection mSensorBatteryLevel;
    SDK::Sensor::Connection mSensorBatteryMetrics;
    SDK::Sensor::Connection mSensorBatteryCharging;
    SDK::Sensor::Connection mSensorWristMotion;
    SDK::Sensor::Connection mSensorFusion;
    SDK::Sensor::Connection mSensorRunningCadence;
    bool                    mSensorsConnected = false;
    bool                    mGpsOn            = false;   ///< the receiver is wanted (position and speed connected)
    bool                    mCharging         = false;   ///< on a charger (USB power, charging or full)
#ifdef BCKYRD_TEST_YARDS
    float                   mBatteryAvgMa     = 0.0f;
    uint32_t                mBatteryLogMs     = 0;
#endif

    struct {
        bool  fix       = false;
        float latitude  = 0.0f;
        float longitude = 0.0f;
    } mGps;
    bool  mPrevFix          = false;
    bool  mFirstFixLogged   = false;
    float mGpsSpeedMs       = 0.0f;
    bool  mGpsSpeedValid    = false;
    bool  mGpsSpeedFresh    = false;
    bool  mGpsPosFresh      = false;

    struct {
        float cadenceSpm   = 0.0f;
        bool  cadenceValid = false;
    } mCadence;

    SDK::Metric::MonotonicTime<SDK::Interface::ISystem> mTimeTracker;
    SDK::Metric::GpsSpeedFilter<skSpeedSmoothTicks, skSpeedScaleTau, skSpeedChordTicks> mSpeedFilter;
    SDK::Metric::VariableCounter mHrCounter;
    float                        mHrTrust       = 0.0f;
    uint8_t                      mHrSource      = 0;
    uint8_t                      mHrOpticalBpm  = 0;
    uint8_t                      mHrExternalBpm = 0;
    bool                         mHrSampled     = false;
    uint32_t                     mHrSampleMs    = 0;
    SDK::Filter::SimpleLPF       mAltitudeFilter;
    SDK::Metric::DeltaCounter    mAltitudeCounter;
    float                        mSeaLevelPressure = 0.0f;
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatterySoc;
    SDK::Metric::ThrottledSample<float, SDK::Interface::ISystem> mBatteryVoltage;

    WristTiltDetector mWristTiltDetector;

    // -- Run alerts -----------------------------------------------------------------

    RunAlerts::Monitor   mRunAlerts;
    RunAlerts::BuzzClock mBuzzClock;

    // -- Lifecycle --------------------------------------------------------------------

    /// The GPS receiver on or off, as wanted now: on with the screens before
    /// a race, by the race's rule in one (off in rests with GPS in rests
    /// Off), and off throughout with GPS Off. Off means both GPS streams
    /// (position and speed) disconnected: the kernel then stops the chip.
    void updateGps();
    void setGps(bool on);
    void connectSensors();      ///< all but GPS; idempotent, retried each second in a race
    void disconnectSensors();
    void onStartGUI();
    void onStopGUI();
    void onKernelStop();
    void handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data);

    // -- Messages from the screens --------------------------------------------------

    void handleEvent(const CustomMessage::SettingsSave& event);
    void handleEvent(const CustomMessage::RaceStart& event);
    void handleCloseLap();
    void handleUndo();
    /// "I'm still in", from the race menu while OUT (after hold to confirm).
    void handleStillIn();
    void handleEvent(const CustomMessage::RaceEnd& event);
    void handleEvent(const CustomMessage::LapPageRequest& event);

    // -- The race, once a second -------------------------------------------------------

    int64_t now();
    void    second(int64_t nowUtc);
    void    startRace(int64_t startUtc, int64_t nowUtc);
    void    endRace();
    /// The race reached its length (the clock ended it): FINISHED or OUT on
    /// the screens, then saved exactly as End and save.
    void    raceOver(const Backyard::TickResult& r);
    void    discardRace();
    /// A new lap's run starts (a bell, or an undo): the range alerts afresh.
    void    runStarts();
    void    save(int64_t nowUtc);
    bool    inRace() const;   ///< set up and not ended
    const Race::Setup& setup() const;
    uint16_t localMinute(int64_t utc);

    // -- To the screens ---------------------------------------------------------------

    void sendSettings();
    void sendUpdate(Race::Event event, uint32_t countdown = 0);
    void sendSummary();
    Race::Live live();

    // -- FIT --------------------------------------------------------------------------

    void openFit(int64_t startUtc);
    /// Write the lap in progress as it stands at @p endUtc and close the file
    /// (the race goes on: the watch is stopping).
    void closeFitPart(int64_t endUtc);
    void closeFit(int64_t endUtc);
    void onLapEnded(const Backyard::LapEnd& lap) override;
    void writeLaps(const Backyard::LapEnd& lap, const Stretch& run, const Stretch& rest);
    void addFitLap(int64_t fromUtc, int64_t toUtc, uint32_t metres, const Stretch& s,
                   SDK::Fit::Intensity intensity, SDK::Fit::LapTrigger trigger);
    void sampleStretch(uint16_t hr);
    void endStretch(Stretch& into);
    ActivityWriter::RecordData recordData(int64_t nowUtc, uint16_t hr);

    // -- Heart rate ---------------------------------------------------------------------

    bool     hasTrustedHr() const;
    bool     hasFreshTrustedHr() const;
    uint16_t currentHr() const;   ///< 0 without a fresh, trusted reading

    // -- Run alerts ---------------------------------------------------------------------

    void processRunAlerts();
    void playRunAlert(const RunAlerts::Alert& alert);
    void playZoneAlert(SDK::Workout::ZoneAlerts::Alert alert);

    // -- Sound, vibration, light ----------------------------------------------------------

    void setCapabilities();
    void requestAccessoryPrepare();
    void requestAccessoryRelease();
    void notifyNewActivity();
    void backlightOn(uint32_t timeoutMs = skBacklightTimeout);
    /// A race cue: the notes if Sound is on, the vibration if Vibration is on.
    void cue(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count,
             SDK::Message::RequestVibroPlay::Effect effect, uint8_t vibrations, uint16_t vibroGapMs = 200);
    void playWarning(Backyard::Warning warning, uint32_t countdown);
    void playGo();
    void playOut();
    void playLapDone();
    /// "Charge in this rest"; @p now: under 20%, the stronger one.
    void playCharge(bool now);
    void playBuzzerNotes(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count);
    void playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count = 1, uint16_t silenceMs = 100);

    void onWristTilt(uint32_t timestampMs) override;
};

#endif // SERVICE_HPP
