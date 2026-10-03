#include "modding.h"
#include "global.h"
#include "z64player.h"
#include "overlays/actors/ovl_Obj_Taru/z_obj_taru.h"
#include "overlays/effects/ovl_Effect_Ss_G_Splash/z_eff_ss_g_splash.h"

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef PLAYER_STATE1_SWIMMING
#define PLAYER_STATE1_SWIMMING (1 << 27)
#endif

#define POUND_STEER_DEADZONE 30

extern void func_80123140(PlayState* play, Player* player);
extern void Player_Action_96(Player* this, PlayState* play);
extern void func_80834104(PlayState* play, Player* this);
extern s32 func_8082DA90(PlayState* play);
extern void PlayerAnimation_Change(PlayState* play, SkelAnime* skelAnime, PlayerAnimationHeader* anim, f32 playSpeed,
                                   f32 startFrame, f32 endFrame, u8 mode, f32 morphFrames);

u8 gPunchTriggered = FALSE;

s32 isGoronUnderwater(Player* player) {
    return (player->transformation == PLAYER_FORM_GORON) && (player->actor.depthInWater > 0.0f);
}

void enforceGoronBoots(PlayState* play, Player* player) {
    if ((player->currentBoots == PLAYER_BOOTS_GORON) && !(player->stateFlags1 & PLAYER_STATE1_SWIMMING)) {
        return;
    }
    player->stateFlags1 &= ~PLAYER_STATE1_SWIMMING;
    player->currentBoots = PLAYER_BOOTS_GORON;
    player->prevBoots = PLAYER_BOOTS_GORON;
    func_80123140(play, player);
}

//allow c button goron mask for underwater transform as well as the punch to break wooden PF boards. 
void enableAllButtons(PlayState* play) {
    InterfaceContext* interfaceCtx = &play->interfaceCtx;

    gSaveContext.buttonStatus[EQUIP_SLOT_B] = BTN_ENABLED;
    gSaveContext.buttonStatus[EQUIP_SLOT_C_LEFT] = BTN_ENABLED;
    gSaveContext.buttonStatus[EQUIP_SLOT_C_DOWN] = BTN_ENABLED;
    gSaveContext.buttonStatus[EQUIP_SLOT_C_RIGHT] = BTN_ENABLED;

    interfaceCtx->bAlpha = 255;
    interfaceCtx->cLeftAlpha = 255;
    interfaceCtx->cDownAlpha = 255;
    interfaceCtx->cRightAlpha = 255;
}

void enableMaskButtons(PlayState* play) {
    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    s32 i;

    for (i = EQUIP_SLOT_C_LEFT; i <= EQUIP_SLOT_C_RIGHT; i++) {
        ItemId item = GET_CUR_FORM_BTN_ITEM(i);

        if ((item < ITEM_MASK_DEKU) || (item > ITEM_MASK_FIERCE_DEITY)) {
            continue;
        }

        gSaveContext.buttonStatus[i] = BTN_ENABLED;

        if (i == EQUIP_SLOT_C_LEFT) {
            interfaceCtx->cLeftAlpha = 255;
        } else if (i == EQUIP_SLOT_C_DOWN) {
            interfaceCtx->cDownAlpha = 255;
        } else {
            interfaceCtx->cRightAlpha = 255;
        }
    }
}

// Allow the goron pound to be controlled when underwater to allow easier entry into pipes/underwater alcoves.
s32 isSteeringPound(Player* player, Input* input) {
    s32 stickSq = SQ(input->rel.stick_x) + SQ(input->rel.stick_y);

    return (player->actionFunc == Player_Action_96) && !(player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
           (stickSq > SQ(POUND_STEER_DEADZONE));
}

void applyUnderwaterState(Player* player, PlayState* play, Input* input) {
    player->underwaterTimer = 0;
    player->stateFlags2 &= ~PLAYER_STATE2_400;

    if (isSteeringPound(player, input) && (player->speedXZ < 2.0f)) {
        player->speedXZ = 2.5f;
    }

    enableAllButtons(play);
}

// Game doesn't register punch hitboxes underwater
void registerUnderwaterMelee(PlayState* play, Player* player) {
    if (player->meleeWeaponState < PLAYER_MELEE_WEAPON_STATE_1) {
        return;
    }

    CollisionCheck_SetAT(play, &play->colChkCtx, &player->meleeWeaponQuads[0].base);
    CollisionCheck_SetAT(play, &play->colChkCtx, &player->meleeWeaponQuads[1].base);
}
void breakNearbyObjects(PlayState* play, Player* player) {
    Actor* actor;
    f32 distSq;

    if ((player->transformation != PLAYER_FORM_GORON) || (player->meleeWeaponState < PLAYER_MELEE_WEAPON_STATE_1)) {
        gPunchTriggered = FALSE;
        return;
    }

    if (gPunchTriggered) {
        return;
    }

    gPunchTriggered = TRUE;

    for (actor = play->actorCtx.actorLists[ACTORCAT_BG].first; actor != NULL; actor = actor->next) {
        distSq = Math3D_Vec3fDistSq(&player->actor.world.pos, &actor->world.pos);

        if (distSq >= SQ(150.0f)) {
            continue;
        }

        if (actor->id == ACTOR_OBJ_TARU) {
            if (OBJ_TARU_GET_80(actor) && (player->actor.depthInWater > 0.0f)) {
                actor->home.rot.z = 1;
            }
        } else if (actor->id == ACTOR_OBJ_YASI) {
            actor->home.rot.z = 1;
        } else if (actor->id == ACTOR_OBJ_TREE) {
            actor->home.rot.y = 1;
        }
    }

    for (actor = play->actorCtx.actorLists[ACTORCAT_PROP].first; actor != NULL; actor = actor->next) {
        distSq = Math3D_Vec3fDistSq(&player->actor.world.pos, &actor->world.pos);

        if (distSq >= SQ(50.0f)) {
            continue;
        }

        if (actor->id == ACTOR_OBJ_YASI) {
            actor->home.rot.z = 1;
        } else if ((actor->id == ACTOR_EN_WOOD02) || (actor->id == ACTOR_EN_SNOWWD) || (actor->id == ACTOR_OBJ_TREE)) {
            actor->home.rot.y = 1;
        }
    }
}
RECOMP_HOOK("func_80123140") void forceGoronBootRow(PlayState* play, Player* player) {
    if (player->transformation == PLAYER_FORM_GORON) {
        player->currentBoots = PLAYER_BOOTS_GORON;
    }
}

RECOMP_HOOK("Player_UpdateCommon") void updateIronGoron(Player* this, PlayState* play, Input* input) {
    if (this != GET_PLAYER(play)) {
        return;
    }

    if (this->transformation == PLAYER_FORM_GORON) {
        enforceGoronBoots(play, this);

        if (this->actor.depthInWater > 0.0f) {
            applyUnderwaterState(this, play, input);
            registerUnderwaterMelee(play, this);
        }
    } else if (this->stateFlags1 & PLAYER_STATE1_SWIMMING) {
        enableMaskButtons(play);
    }

    breakNearbyObjects(play, this);
}

RECOMP_PATCH s32 func_8082FD0C(Player* this, s32 item) {
    if ((item >= ITEM_MASK_DEKU) && (item <= ITEM_MASK_FIERCE_DEITY)) {
        return TRUE;
    }
    if (this->stateFlags1 & (PLAYER_STATE1_SWIMMING | (1 << 0))) {
        return FALSE;
    }

    return TRUE;
}

// Goron drowning death; skipped while underwater
RECOMP_PATCH void func_80834140(PlayState* play, Player* this, PlayerAnimationHeader* anim) {
    if (isGoronUnderwater(this) && (this->actor.colChkInfo.health > 0)) {
        return;
    }

    if (!(this->stateFlags1 & PLAYER_STATE1_DEAD)) {
        func_80834104(play, this);
        if (func_8082DA90(play)) {
            this->av2.actionVar2 = -30;
        }
        this->stateFlags1 |= PLAYER_STATE1_DEAD;
        PlayerAnimation_Change(play, &this->skelAnime, anim, 1.0f, 0.0f, 84.0f, ANIMMODE_ONCE, -6.0f);
        this->av1.actionVar1 = 1;
        this->speedXZ = 0.0f;
    }
}

// Skip splash spam while Goron walks underwater. This shit is obnoxious otherwise. 
RECOMP_PATCH s32 func_80837730(PlayState* play, Player* this, f32 arg2, s32 scale) {
    f32 absVelocity;
    WaterBox* waterBox;
    f32 depth;
    Vec3f pos;

    if ((this->transformation == PLAYER_FORM_GORON) && (this->actor.depthInWater > 55.0f)) {
        return FALSE;
    }

    absVelocity = fabsf(arg2);
    if (absVelocity <= 2.0f) {
        return FALSE;
    }

    Math_Vec3f_Copy(&pos, &this->bodyPartsPos[PLAYER_BODYPART_WAIST]);
    pos.y += 20.0f;

    if (WaterBox_GetSurface1(play, &play->colCtx, pos.x, pos.z, &pos.y, &waterBox)) {
        depth = pos.y - this->bodyPartsPos[PLAYER_BODYPART_LEFT_FOOT].y;
        if ((depth > -2.0f) && (depth < 100.0f)) {
            EffectSsGSplash_Spawn(play, &pos, NULL, NULL,
                                  (absVelocity <= 10.0f) ? EFFSSGSPLASH_TYPE_0 : EFFSSGSPLASH_TYPE_1, scale);
            return TRUE;
        }
    }

    return FALSE;
}

// Game calls this every frame Goron is in deep water; only reset form on death
RECOMP_PATCH void func_808345C8(void) {
    if ((INV_CONTENT(ITEM_MASK_DEKU) == ITEM_MASK_DEKU) && (gSaveContext.save.saveInfo.playerData.health == 0)) {
        gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
        gSaveContext.save.equippedMask = PLAYER_MASK_NONE;
    }
}