/**
 ******************************************************************************
 * @file    MomentScreens.cpp
 * @brief   The full-screen moments, OUT, the race menu and hold to confirm
 *          (see RaceScreens.hpp).
 *
 * A moment fills the screen with its colour and prints in black: amber for
 * the 5 and 1 minute warnings, lime for GO, teal for a lap done, red for
 * OUT. The last 10 s before a bell are black with a red ring, so the
 * countdown number stands out on its own.
 ******************************************************************************
 */

#include "gui/screens/RaceScreens.hpp"

#include <cstdio>

#include "SDK/GUI/Button.hpp"

#include "gui/race/RaceFormat.hpp"
#include "gui/race/RaceLayout.hpp"
#include "gui/race/RaceStrings.hpp"
#include "gui/widgets/Ui.hpp"
#include "gui/screens/ScreenManager.hpp"

namespace S = RaceStrings;
namespace L = RaceLayout;
namespace P = Theme::Palette;
using Theme::Type;
using Btn  = Widgets::Buttons;
using Item = SDK::LVGL::WheelMenu::Item;
namespace Key = SDK::GUI::Button;

namespace
{
constexpr uint32_t kInk = P::kOnColour;   ///< text on a coloured screen

// How long a moment stays before the race face comes back by itself.
constexpr uint32_t kWarningMs = 10000;
constexpr uint32_t kGoMs      = 3000;
constexpr uint32_t kLapDoneMs = 5000;
constexpr uint32_t kResumedMs = 5000;
constexpr uint32_t kFinishedMs = 5000;   ///< then the summary (once the race is saved)

ScreenManager& screens()
{
    return ScreenManager::instance();
}

lv_obj_t* heroText(lv_obj_t* root, const char* s, int32_t baseline, uint32_t colour)
{
    return RaceUi::textOnBaseline(root, Type::Huge, s, 120 - L::kMomentHeroW / 2, baseline,
                                  L::kMomentHeroW, LV_TEXT_ALIGN_CENTER, colour);
}

lv_obj_t* subText(lv_obj_t* root, Type t, const char* s, int32_t y, uint32_t colour, int32_t w)
{
    return RaceUi::text(root, t, s, 120 - w / 2, y, w, LV_TEXT_ALIGN_CENTER, colour);
}
} // namespace

void MomentScreen::build()
{
    const Race::View& v = mModel.race();
    char line[40];
    mButtons = std::make_unique<Btn>(mRoot);

    switch (mKind) {
        case Kind::FiveMin:
        case Kind::OneMin: {
            const bool five = mKind == Kind::FiveMin;
            const bool run  = v.live.phase == Race::Phase::Run;
            RaceUi::fillScreen(mRoot, P::kWarnAmber);
            heroText(mRoot, five ? S::k5Min : S::k1Min, 118, kInk);
            subText(mRoot, Type::Choice, run ? S::kToFinish : S::kToTheBell, 128, kInk, L::kMomentSubW);
            if (run) {
                RaceFormat::needLine(line, sizeof(line), v.live.needSkm, v.setup.imperial);
            } else {
                RaceFormat::bellAt(line, sizeof(line), v.live.bellMin, v.live.h12);
            }
            subText(mRoot, Type::Body, line, 160, kInk, L::kMomentLineW);
            // Any button takes the warning away; R2 is the hint. In RUN, R1
            // finishes the lap here too, as on the race face.
            mButtons->set(Btn::NONE, Btn::NONE, run ? Btn::GREEN : Btn::NONE, Btn::WHITE);
            break;
        }

        case Kind::Countdown: {
            mRing = std::make_unique<Widgets::TimerRing>(mRoot);
            mRing->setColor(P::kOutRed);
            mRing->setRemaining(v.live.secLeft >= 10 ? 1000u : static_cast<uint32_t>(v.live.secLeft) * 100u);
            Ui::Header header(mRoot, S::kBellIn);
            char n[8];
            std::snprintf(n, sizeof(n), "%u", unsigned(v.live.secLeft));
            heroText(mRoot, n, 140, P::kText);
            // The lap the bell starts; on the race's last lap it starts none.
            if (!mModel.onLastLap()) {
                RaceFormat::yardTitle(line, sizeof(line), static_cast<uint16_t>(v.live.yard + 1));
                subText(mRoot, Type::Title, line, 150, P::kText, L::kMomentSubW);
            }
            mButtons->set(Btn::NONE, Btn::NONE, v.live.phase == Race::Phase::Run ? Btn::GREEN : Btn::NONE,
                          Btn::NONE);
            break;
        }

        case Kind::Go: {
            RaceUi::fillScreen(mRoot, P::kRunLime);
            heroText(mRoot, S::kGo, 124, kInk);
            RaceFormat::yardTitle(line, sizeof(line), v.live.yard);
            subText(mRoot, Type::Title, line, 134, kInk, L::kMomentSubW);
            mButtons->set(Btn::NONE, Btn::NONE, Btn::NONE, Btn::NONE);
            break;
        }

        case Kind::LapDone: {
            RaceUi::fillScreen(mRoot, P::kDoneTeal);
            RaceFormat::yardLabel(line, sizeof(line), v.live.yard);
            subText(mRoot, Type::Choice, line, 44, kInk, L::kMomentSubW);
            heroText(mRoot, S::kDone, 116, kInk);
            RaceFormat::duration(line, sizeof(line), v.live.runSec);
            subText(mRoot, Type::Title, line, 120, kInk, L::kMomentSubW);
            // No rest after the race's last lap: FINISHED follows the Undo.
            if (!mModel.onLastLap()) {
                RaceFormat::restLine(line, sizeof(line), v.live.secLeft);
                subText(mRoot, Type::Body, line, 156, kInk, L::kMomentLineW);
            }
            if (v.live.undoSec > 0) {
                char u[16];
                RaceFormat::undo(u, sizeof(u), v.live.undoSec);
                mPill = std::make_unique<RaceUi::Pill>(mRoot, 120 - L::kUndoPillW / 2, 182, L::kUndoPillW,
                                                       28, P::kBackground, u, Type::Choice, P::kText);
            }
            // On the last lap it stays until FINISHED: no R2 back to a REST.
            mButtons->set(Btn::NONE, Btn::NONE, v.live.undoSec > 0 ? Btn::AMBER : Btn::NONE,
                          mModel.onLastLap() ? Btn::NONE : Btn::WHITE);
            break;
        }

        case Kind::Finished: {
            // The race is complete: laps and the total time, while the
            // service saves it. Title, as the Huge face has no F, S or H.
            RaceUi::fillScreen(mRoot, P::kDoneTeal);
            RaceUi::textOnBaseline(mRoot, Type::Title, S::kFinished, 120 - L::kMomentSubW / 2, 96,
                                   L::kMomentSubW, LV_TEXT_ALIGN_CENTER, kInk);
            RaceFormat::lapCount(line, sizeof(line), v.live.yardsDone);
            subText(mRoot, Type::Choice, line, 106, kInk, L::kMomentSubW);
            RaceFormat::hours(line, sizeof(line), v.live.raceSec);
            RaceUi::textOnBaseline(mRoot, Type::Big, line, 120 - L::kMomentHeroW / 2, 176, L::kMomentHeroW,
                                   LV_TEXT_ALIGN_CENTER, kInk);
            // Any button opens the summary; R2 is the hint.
            mButtons->set(Btn::NONE, Btn::NONE, Btn::NONE, Btn::WHITE);
            break;
        }

        case Kind::Charge:
        case Kind::ChargeNow: {
            // Title, as the Huge face has no C, H or R. The red one is lower
            // down the screen to leave room for its two lines.
            const bool now = mKind == Kind::ChargeNow;
            const int32_t top = now ? -8 : 16;
            RaceUi::fillScreen(mRoot, now ? P::kOutRed : P::kWarnAmber);
            RaceUi::textOnBaseline(mRoot, Type::Title, S::kChargeIn, 120 - L::kMomentSubW / 2, 78 + top,
                                   L::kMomentSubW, LV_TEXT_ALIGN_CENTER, kInk);
            RaceUi::textOnBaseline(mRoot, Type::Title, S::kThisRest, 120 - L::kMomentSubW / 2, 112 + top,
                                   L::kMomentSubW, LV_TEXT_ALIGN_CENTER, kInk);
            std::snprintf(line, sizeof(line), S::kBatteryLine, unsigned(v.battery));
            subText(mRoot, Type::Body, line, 122 + top, kInk, L::kMomentLineW);
            if (now) {
                const char* note[3] = { S::kChargeNow1, S::kChargeNow2, S::kChargeNow3 };
                for (int32_t i = 0; i < 3; ++i) {
                    subText(mRoot, Type::Caption, note[i], L::kChargeNoteY + i * L::kChargeNotePitch, kInk,
                            L::kChargeNoteW);
                }
            }
            // Any button takes it away; R2 is the hint.
            mButtons->set(Btn::NONE, Btn::NONE, Btn::NONE, Btn::WHITE);
            break;
        }

        case Kind::Resumed: {
            mMark = std::make_unique<Ui::Mark>(mRoot, 120, 58, 18);
            mMark->set(Ui::Mark::Kind::TICK, P::kDoneTeal);
            const lv_font_t* f = Theme::fitTitle(S::kRaceResumed, L::kMomentSubW);
            lv_obj_t* t = Theme::label(mRoot, f, S::kRaceResumed, 120 - L::kMomentSubW / 2, 0,
                                       L::kMomentSubW);
            Theme::placeOnBaseline(t, f, 116);
            RaceFormat::resumedLine(line, sizeof(line), v.live.yard, v.live.secLeft);
            subText(mRoot, Type::Body, line, 126, P::kText, L::kMomentMidW);
            Theme::hline(mRoot, 60, 158, 120);
            subText(mRoot, Type::Caption, S::kClockKept, 166, P::kText, L::kLineW);
            mButtons->set(Btn::NONE, Btn::NONE, Btn::AMBER, Btn::NONE);
            break;
        }
    }
}

void MomentScreen::timeoutCb(void* user)
{
    auto* self = static_cast<MomentScreen*>(user);
    if (self->mKind == Kind::Finished) {
        self->mModel.toSummary();
    } else {
        self->mModel.backToRace();
    }
}

uint32_t MomentScreen::sShownAt = 0;

void MomentScreen::onShow()
{
    uint32_t ms = 0;
    switch (mKind) {
        case Kind::FiveMin:
        case Kind::OneMin:
        case Kind::Charge:
        case Kind::ChargeNow: ms = kWarningMs; break;
        case Kind::Go:     ms = kGoMs; break;
        case Kind::LapDone:
            if (mModel.onLastLap()) {
                return;   // the end of its Undo brings FINISHED (or the summary)
            }
            ms = kLapDoneMs;
            break;
        case Kind::Resumed: ms = kResumedMs; break;
        case Kind::Finished: ms = kFinishedMs; break;
        case Kind::Countdown:
        default:            return;   // the bell ends it
    }
    // Built again for the undo count: the time runs on from the first showing.
    if (!screens().rebuilt()) {
        sShownAt = lv_tick_get();
    }
    const uint32_t gone = lv_tick_elaps(sShownAt);
    mTimer.start(gone < ms ? ms - gone : 1, &MomentScreen::timeoutCb, this);
}

void MomentScreen::onKey(uint8_t code)
{
    if (!Model::isClickKey(code)) {
        return;
    }
    switch (mKind) {
        case Kind::LapDone:
            if (code == Key::R1) {
                if (mModel.race().live.undoSec > 0) {
                    mModel.undo();   // the service answers with Undone: back to RUN
                }
                return;
            }
            if (mModel.onLastLap()) {
                return;   // no REST to go back to: it stays until FINISHED
            }
            break;
        case Kind::Finished:
            mModel.toSummary();
            return;
        case Kind::FiveMin:
        case Kind::OneMin:
        case Kind::Countdown:
            if (mKind == Kind::Countdown) {
                mModel.ui().countdownOff = true;   // not again before the bell
            }
            if (code == Key::R1 && mModel.race().live.phase == Race::Phase::Run) {
                mModel.closeLap();   // the service answers with LapDone
                return;
            }
            break;
        default:
            break;
    }
    mModel.backToRace();
}

void MomentScreen::onRaceUpdate()
{
    // The undo count goes down on the lap done screen; the others stay as built.
    if (mKind == Kind::LapDone) {
        screens().refresh();
    }
}

// -----------------------------------------------------------------------------

void OutScreen::build()
{
    RaceUi::fillScreen(mRoot, P::kOutRed);
    heroText(mRoot, S::kOut, 92, kInk);
    char line[32];
    // The lap the bell caught: the one after the last official lap. By the
    // time OUT shows, live.yard is already the next lap.
    std::snprintf(line, sizeof(line), S::kNotFinished, unsigned(mModel.race().live.yardsDone + 1u));
    subText(mRoot, Type::Body, line, 98, kInk, L::kMomentMidW);

    // The choices: the selected one on a black pill, the other on the red.
    // Both in white, so neither reads as dark on red. When that was the
    // race's last lap there is no next lap to keep going in: End race only.
    const bool over = !mModel.race().active;
    struct Choice { const char* main; const char* sub; int32_t y; int32_t h; int32_t w; };
    const Choice choices[2] = {
        { S::kKeepGoing, S::kUnofficialSub, 126, 48, L::kOutChoiceW - 20 },
        { S::kEndRace,   nullptr,           180, 32, 130 },
    };
    for (uint8_t i = over ? 1 : 0; i < 2; ++i) {
        const Choice& c = choices[i];
        const bool sel = i == mSelected;
        const uint32_t ink = P::kText;
        if (sel) {
            Theme::box(mRoot, 120 - c.w / 2, c.y, c.w, c.h, P::kBackground, c.h / 2);
        }
        RaceUi::text(mRoot, Type::Choice, c.main, 120 - c.w / 2, c.y + 3, c.w, LV_TEXT_ALIGN_CENTER, ink);
        if (c.sub) {
            RaceUi::text(mRoot, Type::Caption, c.sub, 120 - c.w / 2, c.y + 25, c.w, LV_TEXT_ALIGN_CENTER, ink);
        }
    }

    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(over ? Btn::NONE : Btn::WHITE, over ? Btn::NONE : Btn::WHITE, Btn::AMBER, Btn::NONE);
}

void OutScreen::onKey(uint8_t code)
{
    Model::UiState& ui = mModel.ui();
    const bool over = !mModel.race().active;
    switch (code) {
        case Key::L1:
        case Key::L2:
            if (over) {
                break;   // End race is the only choice
            }
            ui.outSel = mSelected == 0 ? 1 : 0;
            screens().refresh();
            break;
        case Key::R1:   // click: Keep going
            if (mSelected == 0) {
                // A second R1 straight after would finish the unofficial lap:
                // RUN ignores R1 for a moment (RaceScreen::kKeepGoingGuardMs).
                ui.keepGoingGuard = true;
                ui.keepGoingAt    = lv_tick_get();
                mModel.backToRace();
            }
            break;
        case Key::R1_PRESS:   // hold: End race
            if (mSelected == 1) {
                ui.holdFrom = static_cast<uint8_t>(ScreenId::Out);
                screens().goTo(ScreenId::HoldEnd);
            }
            break;
        default:
            break;
    }
}

// -----------------------------------------------------------------------------

void RaceMenuScreen::build()
{
    Ui::Header header(mRoot, S::kRaceHeader);
    RaceUi::text(mRoot, Type::Caption, S::kClockRuns, 120 - L::kLineW / 2, 50, L::kLineW);

    // While OUT, "I'm still in" comes second: the runner finished the lap the
    // watch thinks they missed (a flat battery, a lost press) and every lap since.
    mCount = 0;
    mChoices[mCount++] = Choice::Resume;
    if (mModel.race().live.unofficial) {
        mChoices[mCount++] = Choice::StillIn;
    }
    mChoices[mCount++] = Choice::End;
    mChoices[mCount++] = Choice::Discard;
    for (uint8_t i = 0; i < mCount; ++i) {
        const char* name = S::kResume;
        switch (mChoices[i]) {
            case Choice::StillIn: name = S::kStillIn; break;
            case Choice::End:     name = S::kEndAndSave; break;
            case Choice::Discard: name = S::kDiscard; break;
            case Choice::Resume:
            default:              break;
        }
        mItems[i].text = name;
        mItems[i].centerFont = Theme::fitTitle(name, L::kLensW);
    }
    mWheel = std::make_unique<RaceUi::Wheel>(mRoot, mItems, mCount);
    mWheel->select(mSelected < mCount ? mSelected : 0);

    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::NONE, Btn::NONE, Btn::AMBER, Btn::WHITE);
}

void RaceMenuScreen::onHide()
{
    mModel.ui().menuSel = static_cast<uint8_t>(mWheel->selected());
}

void RaceMenuScreen::onKey(uint8_t code)
{
    switch (code) {
        case Key::L1: mWheel->prev(); break;
        case Key::L2: mWheel->next(); break;
        case Key::R1:         // click: Resume
            if (mChoices[mWheel->selected()] == Choice::Resume) {
                mModel.backToRace();
            }
            break;
        case Key::R1_PRESS: { // hold: I'm still in, End and save, or Discard
            const Choice c = mChoices[mWheel->selected()];
            if (c != Choice::Resume) {
                mModel.ui().holdFrom = static_cast<uint8_t>(ScreenId::RaceMenu);
                screens().goTo(c == Choice::StillIn ? ScreenId::HoldStillIn
                               : c == Choice::End   ? ScreenId::HoldEnd
                                                    : ScreenId::HoldDiscard);
            }
            break;
        }
        case Key::R2: mModel.backToRace(); break;
        default: break;
    }
}

// -----------------------------------------------------------------------------

void HoldScreen::build()
{
    const Race::View& v = mModel.race();
    const bool discard = mAction == Action::Discard;
    // End: R1's action green. Discard: red. Stay in: RUN's lime, back in the race.
    const uint32_t colour = discard ? P::kOutRed : mAction == Action::StillIn ? P::kRunLime : P::kAction;
    mRing = std::make_unique<Widgets::TimerRing>(mRoot);
    mRing->setColor(colour);
    mRing->setProgress(v.holdPermille);

    RaceUi::text(mRoot, Type::Body, S::kHoldR1, 60, 56, 120);
    const char* what = discard ? S::kHoldToDiscard : mAction == Action::StillIn ? S::kHoldToStayIn : S::kHoldToEnd;
    const lv_font_t* f = Theme::fitTitle(what, L::kMomentSubW);
    Theme::label(mRoot, f, what, 120 - L::kMomentSubW / 2, 80, L::kMomentSubW);

    mNumber = heroText(mRoot, "3", 178, P::kText);
    show(v.holdPermille);

    // Releasing R1 before the end cancels.
    mButtons = std::make_unique<Btn>(mRoot);
    mButtons->set(Btn::NONE, Btn::NONE, discard ? Btn::RED : Btn::GREEN, Btn::NONE);
}

HoldScreen::~HoldScreen()
{
    if (mRunning) {
        lv_anim_delete(this, &HoldScreen::animCb);
    }
}

void HoldScreen::show(uint16_t permille)
{
    mModel.race().holdPermille = permille;
    if (mRing) {
        mRing->setProgress(permille);
    }
    if (mNumber) {
        char n[12];
        const unsigned left = 3u - (static_cast<unsigned>(permille) * 3u) / 1000u;
        std::snprintf(n, sizeof(n), "%u", left < 1 ? 1u : left);
        lv_label_set_text(mNumber, n);
    }
}

void HoldScreen::onShow()
{
#ifndef BCKYRD_DESIGN_GALLERY
    show(0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, this);
    lv_anim_set_exec_cb(&a, &HoldScreen::animCb);
    lv_anim_set_values(&a, 0, 1000);
    lv_anim_set_duration(&a, kHoldMs);
    lv_anim_set_completed_cb(&a, &HoldScreen::doneCb);
    lv_anim_start(&a);
    mRunning = true;
#endif
}

void HoldScreen::animCb(void* var, int32_t permille)
{
    static_cast<HoldScreen*>(var)->show(static_cast<uint16_t>(permille));
}

void HoldScreen::doneCb(lv_anim_t* a)
{
    auto* self = static_cast<HoldScreen*>(a->var);
    self->mRunning = false;
    if (!self->mDone) {
        self->mDone = true;
        self->show(1000);
        // The service saves (or throws away) the race and answers with Ended
        // or Discarded, which brings up the summary or Home. "I'm still in":
        // it counts the laps since OUT and answers with StillIn, back to RUN or REST.
        if (self->mAction == Action::StillIn) {
            self->mModel.stillIn();
        } else {
            self->mModel.endRace(self->mAction == Action::Discard);
        }
    }
}

void HoldScreen::cancel()
{
    if (mDone) {
        return;
    }
    if (mRunning) {
        lv_anim_delete(this, &HoldScreen::animCb);
        mRunning = false;
    }
    mDone = true;
    mModel.race().holdPermille = 0;
    screens().goTo(static_cast<ScreenId>(mModel.ui().holdFrom));
}

void HoldScreen::onKey(uint8_t code)
{
    if (code == Key::R1_RELEASE) {
        cancel();
    }
}
