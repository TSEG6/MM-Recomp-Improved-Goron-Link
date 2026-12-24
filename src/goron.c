#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "recompconfig.h"

#define ROLL_TAP_FRAMES 12
#define ROLL_MAX_SLOPE DEG_TO_BINANG(47.0f)

typedef enum RollState {
    /* 0 */ ROLL_STATE_START,
    /* 1 */ ROLL_STATE_HOLD,
    /* 2 */ ROLL_STATE_TOGGLE,
    /* 3 */ ROLL_STATE_STOP
} RollState;

extern Input* sPlayerControlInput;

static RollState sRollState = ROLL_STATE_START;
static s16 sRollTapTimer = 0;
static Player* sRollPlayer = NULL;
static s32 sRollLanded = false;
static Player* sSpeedPlayer = NULL;
static s16 sSpeedFloorPitch = 0;
static s32 sSpikeSlope = false;
static s16 sSpikeFloorPitch = 0;

static s32 Goron_IsSmallSlope(Player* this) {
    return ABS_ALT(this->floorPitch) <= ROLL_MAX_SLOPE;
}

static void Goron_UpdateRollInput(PlayState* play) {
    Input* input = sPlayerControlInput;

    switch (sRollState) {
        case ROLL_STATE_START:
            if (!CHECK_BTN_ALL(input->cur.button, BTN_A)) {
                sRollState = ROLL_STATE_TOGGLE;
            } else if (DECR(sRollTapTimer) == 0) {
                sRollState = ROLL_STATE_HOLD;
            }
            break;

        case ROLL_STATE_TOGGLE:
            if (CHECK_BTN_ALL(input->press.button, BTN_A)) {
                sRollState = ROLL_STATE_STOP;
            }
            break;

        default:
            break;
    }

    if ((sRollState == ROLL_STATE_TOGGLE) && Player_InCsMode(play)) {
        sRollState = ROLL_STATE_STOP;
    }

    if (sRollState == ROLL_STATE_TOGGLE) {
        input->cur.button |= BTN_A;
    } else if (sRollState == ROLL_STATE_STOP) {
        input->cur.button &= ~BTN_A;
    }
}

RECOMP_HOOK("func_80836AD8") void Goron_SetupRoll(PlayState* play, Player* this) {
    sRollState = ROLL_STATE_START;
    sRollTapTimer = ROLL_TAP_FRAMES;
}

RECOMP_HOOK("Player_Action_96") void Goron_Roll(Player* this, PlayState* play) {
    sRollPlayer = this;
    sRollLanded = false;

    Goron_UpdateRollInput(play);

    if (((this->av1.actionVar1 > 4) || (this->unk_B86[1] != 0)) &&
        (this->actor.bgCheckFlags & BGCHECKFLAG_GROUND_TOUCH)) {
        this->actor.bgCheckFlags &= ~BGCHECKFLAG_GROUND_TOUCH;
        sRollLanded = true;
    }

    // Stops the spikes from failing at the top of a jump
    if ((this->unk_B86[1] != 0) && !(this->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        this->av1.actionVar1 = 6;
    }
}

RECOMP_HOOK_RETURN("Player_Action_96") void Goron_RollReturn() {
    if (sRollLanded) {
        sRollPlayer->actor.bgCheckFlags |= BGCHECKFLAG_GROUND_TOUCH;
    }
    sRollPlayer = NULL;
}

// Slope speed moment
RECOMP_HOOK("Player_CalcSpeedAndYawFromControlStick") void Goron_CalcSpeed(PlayState* play, Player* this, f32* outSpeedTarget, s16* outYawTarget, f32 speedMode) {
    sSpeedPlayer = NULL;

    if ((this == sRollPlayer) && Goron_IsSmallSlope(this)) {
        sSpeedPlayer = this;
        sSpeedFloorPitch = this->floorPitch;
        this->floorPitch = 0;
    }
}

RECOMP_HOOK_RETURN("Player_CalcSpeedAndYawFromControlStick") void Goron_CalcSpeedReturn() {
    if (sSpeedPlayer != NULL) {
        sSpeedPlayer->floorPitch = sSpeedFloorPitch;
        sSpeedPlayer = NULL;
    }
}

// floor pitch moment
RECOMP_HOOK_RETURN("Actor_GetSlopeDirection") void Goron_SpikeSlope() {
    Player* this = sRollPlayer;

    if ((this != NULL) && (this->unk_B86[1] != 0) && Goron_IsSmallSlope(this)) {
        sSpikeSlope = true;
        sSpikeFloorPitch = this->floorPitch;
        this->floorPitch = 0;
    }
}

RECOMP_HOOK("func_808576BC") void Goron_SpikeSlopeEnd(PlayState* play, Player* this) {
    if (sSpikeSlope) {
        this->floorPitch = sSpikeFloorPitch;
        sSpikeSlope = false;
    }
}

RECOMP_HOOK("Player_Action_84") void Goron_Punch(Player* this, PlayState* play) {
    if ((this->transformation == PLAYER_FORM_GORON) && recomp_get_config_u32("fast_punches")) {
        this->skelAnime.playSpeed = PLAYER_ANIM_NORMAL_SPEED;
    }
}
