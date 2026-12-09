/**
 ******************************************************************************
 * @file    SettingsSerializer.cpp
 * @brief   Saves and loads settings.json (see the header).
 ******************************************************************************
 */
#include "SettingsSerializer.hpp"

#include <cassert>
#include <cstring>
#include <memory>
#include <new>

#include "SDK/JSON/JsonStreamWriter.hpp"
#include "SDK/JSON/JsonStreamReader.hpp"

#include "RaceSettings.hpp"
#include "SafeFile.hpp"

#define LOG_MODULE_PRX      "SettingsSerializer"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace
{

/**
 * Read the run alerts, falling back to Off for anything missing or out of
 * range. An inverted pair (Too Fast not quicker than Too Slow, HR Low not
 * below HR High) turns both its limits Off.
 */
void loadRunAlerts(const SDK::JsonStreamReader& reader, Settings::RunAlerts& out)
{
    using RA = Settings::RunAlerts;
    out = RA{};

    // 64-bit, so a value too big for 32 bits fails the range check as it is.
    float    fast = 0.0f;
    float    slow = 0.0f;
    uint64_t high = 0;
    uint64_t low  = 0;
    reader.get("run_alerts.pace_fast",   fast);
    reader.get("run_alerts.pace_slow",   slow);
    reader.get("run_alerts.hr_high",     high);
    reader.get("run_alerts.hr_low",      low);
    reader.get("run_alerts.back_in_tap", out.backInTap);

    // Written so that a NaN fails it too.
    const auto paceOk = [](float p) { return p >= RA::kPaceMinSecPerKm && p <= RA::kPaceMaxSecPerKm; };
    const auto hrOk   = [](uint64_t b) { return b >= RA::kHrMinBpm && b <= RA::kHrMaxBpm; };

    out.paceFastSecPerKm = paceOk(fast) ? fast : 0.0f;
    out.paceSlowSecPerKm = paceOk(slow) ? slow : 0.0f;
    out.hrHighBpm        = hrOk(high) ? static_cast<uint8_t>(high) : 0;
    out.hrLowBpm         = hrOk(low)  ? static_cast<uint8_t>(low)  : 0;

    if (out.paceFastSecPerKm > 0.0f && out.paceSlowSecPerKm > 0.0f
        && out.paceFastSecPerKm >= out.paceSlowSecPerKm) {
        out.paceFastSecPerKm = 0.0f;
        out.paceSlowSecPerKm = 0.0f;
    }
    if (out.hrHighBpm > 0 && out.hrLowBpm > 0 && out.hrLowBpm >= out.hrHighBpm) {
        out.hrHighBpm = 0;
        out.hrLowBpm  = 0;
    }
}

void loadRace(const SDK::JsonStreamReader& reader, Race::Setup& out)
{
    out = Race::Setup{};
    uint64_t yardMin  = out.yardMin;
    uint64_t raceMin  = out.raceMin;
    uint64_t loopM    = out.loopM;
    uint64_t lapClose = static_cast<uint64_t>(out.lapClose);
    reader.get("race.yard_min",  yardMin);
    reader.get("race.race_min",  raceMin);   // missing in older files: No limit
    reader.get("race.loop_m",    loopM);
    reader.get("race.lap_close", lapClose);
    reader.get("race.gps",       out.gps);
    reader.get("race.vibration", out.vibration);
    reader.get("race.sound",     out.sound);
    reader.get("race.warnings",  out.warnings);
    reader.get("race.imperial",  out.imperial);
    reader.get("race.units_set", out.unitsSet);
    reader.get("race.gps_rests", out.gpsInRests);   // missing in older files: Off

    // Out of range: 0, which sanitize() puts back to the default.
    out.yardMin  = yardMin <= 0xFFFF ? static_cast<uint16_t>(yardMin) : 0;
    out.raceMin  = raceMin <= 0xFFFF ? static_cast<uint16_t>(raceMin) : 0xFFFF;   // 0xFFFF: not in the list, so No limit
    out.loopM    = loopM <= 0xFFFFFFFFu ? static_cast<uint32_t>(loopM) : 0;
    out.lapClose = lapClose == 1 ? Race::LapClose::AtDistance : Race::LapClose::Button;
    RaceSettings::sanitize(out);
}

} // namespace

SettingsSerializer::SettingsSerializer(const SDK::Kernel& kernel, const char* pathToFile)
    : mKernel(kernel), mPath(pathToFile)
{
    assert(pathToFile != nullptr);
}

bool SettingsSerializer::save(const Settings& settings)
{
    auto file = SafeFile::begin(mKernel.fs, mPath);
    if (!file) {
        return false;
    }

    {
        SDK::JsonStreamWriter writer(file.get());
        writer.startMap();
        writer.add("version",        static_cast<uint32_t>(Settings::kVersion));
        writer.add("phone_notif_en", settings.phoneNotifEn);

        const Race::Setup& r = settings.race;
        writer.startMap("race");
        writer.add("yard_min",  r.yardMin);
        writer.add("race_min",  r.raceMin);
        writer.add("loop_m",    r.loopM);
        writer.add("lap_close", static_cast<uint8_t>(r.lapClose));
        writer.add("gps",       r.gps);
        writer.add("vibration", r.vibration);
        writer.add("sound",     r.sound);
        writer.add("warnings",  r.warnings);
        writer.add("imperial",  r.imperial);
        writer.add("units_set", r.unitsSet);
        writer.add("gps_rests", r.gpsInRests);
        writer.endMap();

        writer.startMap("run_alerts");
        writer.add("pace_fast",   settings.runAlerts.paceFastSecPerKm);
        writer.add("pace_slow",   settings.runAlerts.paceSlowSecPerKm);
        writer.add("hr_high",     settings.runAlerts.hrHighBpm);
        writer.add("hr_low",      settings.runAlerts.hrLowBpm);
        writer.add("back_in_tap", settings.runAlerts.backInTap);
        writer.endMap();

        writer.endMap();
    }
    return SafeFile::commit(mKernel.fs, std::move(file), mPath, true);
}

bool SettingsSerializer::load(Settings& settings)
{
    settings = Settings{};
    SafeFile::recover(mKernel.fs, mPath);

    auto file = mKernel.fs.file(mPath);
    if (!file || !file->exist() || !file->open(false, false)) {
        return false;
    }
    const size_t fileSize = file->size();
    if (fileSize == 0) {
        file->close();
        return false;
    }
    std::unique_ptr<char[]> buffer(new (std::nothrow) char[fileSize]);
    if (!buffer) {
        file->close();
        return false;
    }
    size_t read = 0;
    const bool status = file->read(buffer.get(), fileSize, read) && read == fileSize;
    file->close();
    if (!status) {
        return false;
    }

    SDK::JsonStreamReader reader(buffer.get(), fileSize);
    if (!reader.validate()) {
        LOG_ERROR("JSON is invalid\n");
        return false;
    }

    uint32_t version = 0;
    reader.get("version", version);
    reader.get("phone_notif_en", settings.phoneNotifEn);
    if (version >= 2) {
        // A RunLVGL file (version 1) has no race settings: the defaults stand.
        loadRace(reader, settings.race);
    }
    loadRunAlerts(reader, settings.runAlerts);
    return true;
}
