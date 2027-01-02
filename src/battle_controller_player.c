#include "global.h"
#include "development.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_arena.h"
#include "battle_controllers.h"
#include "battle_dome.h"
#include "battle_interface.h"
#include "battle_message.h"
#include "battle_setup.h"
#include "battle_z_move.h"
#include "battle_tweaks.h"
#include "bg.h"
#include "data.h"
#include "item.h"
#include "item_menu.h"
#include "link.h"
#include "main.h"
#include "menu.h"
#include "m4a.h"
#include "palette.h"
#include "party_menu.h"
#include "pokeball.h"
#include "pokedex.h"
#include "pokemon.h"
#include "random.h"
#include "recorded_battle.h"
#include "reshow_battle_screen.h"
#include "sound.h"
#include "string_util.h"
#include "task.h"
#include "test_runner.h"
#include "text.h"
#include "util.h"
#include "window.h"
#include "constants/abilities.h"
#include "constants/battle_anim.h"
#include "constants/hold_effects.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/party_menu.h"
#include "constants/songs.h"
#include "constants/trainers.h"
#include "constants/rgb.h"

#include "rogue_assistant.h"
#include "rogue_automation.h"
#include "rogue_campaign.h"
#include "rogue_charms.h"
#include "rogue_controller.h"
#include "rogue_player_customisation.h"

static void PlayerBufferExecCompleted(u32 battler);
static void PlayerHandleLoadMonSprite(u32 battler);
static void PlayerHandleSwitchInAnim(u32 battler);
static void PlayerHandleDrawTrainerPic(u32 battler);
static void PlayerHandleTrainerSlide(u32 battler);
static void PlayerHandleTrainerSlideBack(u32 battler);
static void PlayerHandlePaletteFade(u32 battler);
static void PlayerHandleSuccessBallThrowAnim(u32 battler);
static void PlayerHandlePause(u32 battler);
static void PlayerHandleMoveAnimation(u32 battler);
static void PlayerHandlePrintString(u32 battler);
static void PlayerHandlePrintSelectionString(u32 battler);
static void PlayerHandleChooseAction(u32 battler);
static void PlayerHandleYesNoBox(u32 battler);
static void PlayerHandleChooseMove(u32 battler);
static void PlayerHandleChooseItem(u32 battler);
static void PlayerHandleChoosePokemon(u32 battler);
static void PlayerHandleCmd23(u32 battler);
static void PlayerHandleHealthBarUpdate(u32 battler);
static void PlayerHandleStatusXor(u32 battler);
static void PlayerHandleDMA3Transfer(u32 battler);
static void PlayerHandlePlayBGM(u32 battler);
static void PlayerHandleTwoReturnValues(u32 battler);
static void PlayerHandleChosenMonReturnValue(u32 battler);
static void PlayerHandleOneReturnValue(u32 battler);
static void PlayerHandleOneReturnValue_Duplicate(u32 battler);
static void PlayerHandleIntroTrainerBallThrow(u32 battler);
static void PlayerHandleDrawPartyStatusSummary(u32 battler);
static void PlayerHandleEndBounceEffect(u32 battler);
static void PlayerHandleBattleAnimation(u32 battler);
static void PlayerHandleLinkStandbyMsg(u32 battler);
static void PlayerHandleResetActionMoveSelection(u32 battler);
static void PlayerHandleEndLinkBattle(u32 battler);
static void PlayerHandleBattleDebug(u32 battler);

static void PlayerBufferRunCommand(u32 battler);
static void HandleInputChooseTarget(u32 battler);
static void HandleInputChooseMove(u32 battler);
static void MoveSelectionDisplayPpNumber(u32 battler);
static void MoveSelectionDisplayPpString(u32 battler);
static void MoveSelectionDisplayMoveType(u32 battler);
static void MoveSelectionDisplayMoveNames(u32 battler);
static void HandleMoveSwitching(u32 battler);
static void SwitchIn_HandleSoundAndEnd(u32 battler);
static void WaitForMonSelection(u32 battler);
static void CompleteWhenChoseItem(u32 battler);
static void Task_LaunchLvlUpAnim(u8);
static void Task_PrepareToGiveExpWithExpBar(u8);
static void Task_SetControllerToWaitForString(u8);
static void Task_GiveExpWithExpBar(u8);
static void Task_UpdateLvlInHealthbox(u8);
static void PrintLinkStandbyMsg(void);


static void (*const sPlayerBufferCommands[CONTROLLER_CMDS_COUNT])(u32 battler) =
{
    [CONTROLLER_GETMONDATA]               = BtlController_HandleGetMonData,
    [CONTROLLER_GETRAWMONDATA]            = BtlController_HandleGetRawMonData,
    [CONTROLLER_SETMONDATA]               = BtlController_HandleSetMonData,
    [CONTROLLER_SETRAWMONDATA]            = BtlController_HandleSetRawMonData,
    [CONTROLLER_LOADMONSPRITE]            = PlayerHandleLoadMonSprite,
    [CONTROLLER_SWITCHINANIM]             = PlayerHandleSwitchInAnim,
    [CONTROLLER_RETURNMONTOBALL]          = BtlController_HandleReturnMonToBall,
    [CONTROLLER_DRAWTRAINERPIC]           = PlayerHandleDrawTrainerPic,
    [CONTROLLER_TRAINERSLIDE]             = PlayerHandleTrainerSlide,
    [CONTROLLER_TRAINERSLIDEBACK]         = PlayerHandleTrainerSlideBack,
    [CONTROLLER_FAINTANIMATION]           = BtlController_HandleFaintAnimation,
    [CONTROLLER_PALETTEFADE]              = PlayerHandlePaletteFade,
    [CONTROLLER_SUCCESSBALLTHROWANIM]     = PlayerHandleSuccessBallThrowAnim,
    [CONTROLLER_BALLTHROWANIM]            = PlayerHandleBallThrowAnim,
    [CONTROLLER_PAUSE]                    = PlayerHandlePause,
    [CONTROLLER_MOVEANIMATION]            = PlayerHandleMoveAnimation,
    [CONTROLLER_PRINTSTRING]              = PlayerHandlePrintString,
    [CONTROLLER_PRINTSTRINGPLAYERONLY]    = PlayerHandlePrintSelectionString,
    [CONTROLLER_CHOOSEACTION]             = PlayerHandleChooseAction,
    [CONTROLLER_YESNOBOX]                 = PlayerHandleYesNoBox,
    [CONTROLLER_CHOOSEMOVE]               = PlayerHandleChooseMove,
    [CONTROLLER_OPENBAG]                  = PlayerHandleChooseItem,
    [CONTROLLER_CHOOSEPOKEMON]            = PlayerHandleChoosePokemon,
    [CONTROLLER_23]                       = PlayerHandleCmd23,
    [CONTROLLER_HEALTHBARUPDATE]          = PlayerHandleHealthBarUpdate,
    [CONTROLLER_EXPUPDATE]                = PlayerHandleExpUpdate,
    [CONTROLLER_STATUSICONUPDATE]         = BtlController_HandleStatusIconUpdate,
    [CONTROLLER_STATUSANIMATION]          = BtlController_HandleStatusAnimation,
    [CONTROLLER_STATUSXOR]                = PlayerHandleStatusXor,
    [CONTROLLER_DATATRANSFER]             = BtlController_Empty,
    [CONTROLLER_DMA3TRANSFER]             = PlayerHandleDMA3Transfer,
    [CONTROLLER_PLAYBGM]                  = PlayerHandlePlayBGM,
    [CONTROLLER_32]                       = BtlController_Empty,
    [CONTROLLER_TWORETURNVALUES]          = PlayerHandleTwoReturnValues,
    [CONTROLLER_CHOSENMONRETURNVALUE]     = PlayerHandleChosenMonReturnValue,
    [CONTROLLER_ONERETURNVALUE]           = PlayerHandleOneReturnValue,
    [CONTROLLER_ONERETURNVALUE_DUPLICATE] = PlayerHandleOneReturnValue_Duplicate,
    [CONTROLLER_CLEARUNKVAR]              = BtlController_HandleClearUnkVar,
    [CONTROLLER_SETUNKVAR]                = BtlController_HandleSetUnkVar,
    [CONTROLLER_CLEARUNKFLAG]             = BtlController_HandleClearUnkFlag,
    [CONTROLLER_TOGGLEUNKFLAG]            = BtlController_HandleToggleUnkFlag,
    [CONTROLLER_HITANIMATION]             = BtlController_HandleHitAnimation,
    [CONTROLLER_CANTSWITCH]               = BtlController_Empty,
    [CONTROLLER_PLAYSE]                   = BtlController_HandlePlaySE,
    [CONTROLLER_PLAYFANFAREORBGM]         = BtlController_HandlePlayFanfareOrBGM,
    [CONTROLLER_FAINTINGCRY]              = BtlController_HandleFaintingCry,
    [CONTROLLER_INTROSLIDE]               = BtlController_HandleIntroSlide,
    [CONTROLLER_INTROTRAINERBALLTHROW]    = PlayerHandleIntroTrainerBallThrow,
    [CONTROLLER_DRAWPARTYSTATUSSUMMARY]   = PlayerHandleDrawPartyStatusSummary,
    [CONTROLLER_HIDEPARTYSTATUSSUMMARY]   = BtlController_HandleHidePartyStatusSummary,
    [CONTROLLER_ENDBOUNCE]                = PlayerHandleEndBounceEffect,
    [CONTROLLER_SPRITEINVISIBILITY]       = BtlController_HandleSpriteInvisibility,
    [CONTROLLER_BATTLEANIMATION]          = PlayerHandleBattleAnimation,
    [CONTROLLER_LINKSTANDBYMSG]           = PlayerHandleLinkStandbyMsg,
    [CONTROLLER_RESETACTIONMOVESELECTION] = PlayerHandleResetActionMoveSelection,
    [CONTROLLER_ENDLINKBATTLE]            = PlayerHandleEndLinkBattle,
    [CONTROLLER_DEBUGMENU]                = PlayerHandleBattleDebug,
    [CONTROLLER_TERMINATOR_NOP]           = BtlController_TerminatorNop
};

#if B_LAST_USED_BALL == TRUE && B_LAST_USED_BALL_CYCLE == TRUE
static EWRAM_DATA bool8 sAckBallUseBtn = FALSE;
static EWRAM_DATA bool8 sBallSwapped = FALSE;
#endif

void SetControllerToPlayer(u32 battler)
{
    gBattlerControllerEndFuncs[battler] = PlayerBufferExecCompleted;
    gBattlerControllerFuncs[battler] = PlayerBufferRunCommand;
    gDoingBattleAnim = FALSE;
    gPlayerDpadHoldFrames = 0;
}

static void PlayerBufferExecCompleted(u32 battler)
{
    gBattlerControllerFuncs[battler] = PlayerBufferRunCommand;
    if (gBattleTypeFlags & BATTLE_TYPE_LINK)
    {
        u8 playerId = GetMultiplayerId();

        PrepareBufferDataTransferLink(battler, 2, 4, &playerId);
        gBattleResources->bufferA[battler][0] = CONTROLLER_TERMINATOR_NOP;
    }
    else
    {
        gBattleControllerExecFlags &= ~gBitTable[battler];
    }
}

static void PlayerBufferRunCommand(u32 battler)
{
    if (gBattleControllerExecFlags & gBitTable[battler])
    {
        if (gBattleResources->bufferA[battler][0] < ARRAY_COUNT(sPlayerBufferCommands))
            sPlayerBufferCommands[gBattleResources->bufferA[battler][0]](battler);
        else
            PlayerBufferExecCompleted(battler);
    }
}

static void CompleteOnBattlerSpritePosX_0(u32 battler)
{
    if (gSprites[gBattlerSpriteIds[battler]].x2 == 0)
        PlayerBufferExecCompleted(battler);
}

#if B_LAST_USED_BALL == TRUE && B_LAST_USED_BALL_CYCLE == TRUE
static u16 GetPrevBall(u16 ballId)
{
    u16 ballPrev;
    s32 i, j;
    CompactItemsInBagPocket(&gBagPockets[BALLS_POCKET]);
    for (i = 0; i < gBagPockets[BALLS_POCKET].capacity; i++)
    {
        if (ballId == gBagPockets[BALLS_POCKET].itemSlots[i].itemId)
        {
            if (i <= 0)
            {
                for (j = gBagPockets[BALLS_POCKET].capacity - 1; j >= 0; j--)
                {
                    ballPrev = gBagPockets[BALLS_POCKET].itemSlots[j].itemId;
                    if (ballPrev != ITEM_NONE)
                        return ballPrev;
                }
            }
            i--;
            break;
        }
    }
    return gBagPockets[BALLS_POCKET].itemSlots[i].itemId;
}

static u32 GetNextBall(u32 ballId)
{
    u32 ballNext = ITEM_NONE;
    s32 i;
    CompactItemsInBagPocket(&gBagPockets[BALLS_POCKET]);
    for (i = 1; i < gBagPockets[BALLS_POCKET].capacity; i++)
    {
        if (ballId == gBagPockets[BALLS_POCKET].itemSlots[i-1].itemId)
        {
            ballNext = gBagPockets[BALLS_POCKET].itemSlots[i].itemId;
            break;
        }
    }
    if (ballNext == ITEM_NONE)
        return gBagPockets[BALLS_POCKET].itemSlots[0].itemId; // Zeroth slot
    else
        return ballNext;
}
#endif

#include "battle_overview.h"  /* CLANGD_HEADERS BATTLE_OVERVIEW_MENU */

// Kleen | This is the Fight, Bag, Pokemon and Run screen. Check the overview shortcut
// before normal input so opening it cannot also select an action. Link and replay battles
// keep their own timing.
static void HandleInputChooseAction(u32 battler)
{
    u16 itemId = gBattleResources->bufferA[battler][2] | (gBattleResources->bufferA[battler][3] << 8);

#if DEBUG_BATTLE_MENU == TRUE  /* BATTLE_INSPECTOR */
    // An overworld request waits for the real command controller. The
    // inspector references live battlers, battle windows and the AI tables.
    // Consume a request once, and never during a link or recorded battle.
    if (!(gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_RECORDED | BATTLE_TYPE_WALLY_TUTORIAL))
        && DebugMenuEnabled()  /* DEBUG_MENU_ACCESS BATTLE_INSPECTOR */
        && (DebugConsumeBattleRequest()
            || (JOY_NEW(SELECT_BUTTON) && (gSaveBlockPlayerPtr->optionsButtonMode != OPTIONS_BUTTON_MODE_L_EQUALS_A  /* BATTLE_INSPECTOR FOUR_SAVE_BLOCKS */
                                           || JOY_HELD(R_BUTTON)))))
    {
        BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_DEBUG, 0);
        PlayerBufferExecCompleted(battler);
        return;
    }
#endif
    // Preserve R for quick balls and L=A for players using that layout.  [BATTLE_OVERVIEW_MENU]
    if (!(gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_RECORDED))
        && JOY_NEW(gSaveBlockPlayerPtr->optionsButtonMode == OPTIONS_BUTTON_MODE_L_EQUALS_A ? SELECT_BUTTON : L_BUTTON))  /* BATTLE_INSPECTOR BATTLE_OVERVIEW_MENU FOUR_SAVE_BLOCKS */
    {
        OverviewOpen(battler);
        return;
    }

    DoBounceEffect(battler, BOUNCE_HEALTHBOX, 7, 1);
    DoBounceEffect(battler, BOUNCE_MON, 7, 1);

    if (JOY_REPEAT(DPAD_ANY) && gSaveBlockPlayerPtr->optionsButtonMode == OPTIONS_BUTTON_MODE_L_EQUALS_A)
        gPlayerDpadHoldFrames++;
    else
        gPlayerDpadHoldFrames = 0;

#if B_LAST_USED_BALL == TRUE && B_LAST_USED_BALL_CYCLE == TRUE
    if (!gLastUsedBallMenuPresent)
    {
        sAckBallUseBtn = FALSE;
    }
    else if (JOY_NEW(B_LAST_USED_BALL_BUTTON))
    {
        sAckBallUseBtn = TRUE;
        sBallSwapped = FALSE;
        ArrowsChangeColorLastBallCycle(TRUE);
    }
    if (sAckBallUseBtn)
    {
        if (JOY_HELD(B_LAST_USED_BALL_BUTTON) && (JOY_NEW(DPAD_DOWN) || JOY_NEW(DPAD_RIGHT)))
        {
            bool8 sameBall = FALSE;
            u16 nextBall = GetNextBall(gBallToDisplay);
            sBallSwapped = TRUE;
            if (gBallToDisplay == nextBall)
                sameBall = TRUE;
            else
                gBallToDisplay = nextBall;
            SwapBallToDisplay(sameBall);
            PlaySE(SE_SELECT);
        }
        else if (JOY_HELD(B_LAST_USED_BALL_BUTTON) && (JOY_NEW(DPAD_UP) || JOY_NEW(DPAD_LEFT)))
        {
            bool8 sameBall = FALSE;
            u16 prevBall = GetPrevBall(gBallToDisplay);
            sBallSwapped = TRUE;
            if (gBallToDisplay == prevBall)
                sameBall = TRUE;
            else
                gBallToDisplay = prevBall;
            SwapBallToDisplay(sameBall);
            PlaySE(SE_SELECT);
        }
        else if (JOY_NEW(B_BUTTON) || (!JOY_HELD(B_LAST_USED_BALL_BUTTON) && sBallSwapped))
        {
            sAckBallUseBtn = FALSE;
            sBallSwapped = FALSE;
            ArrowsChangeColorLastBallCycle(FALSE);
        }
        else if (!JOY_HELD(B_LAST_USED_BALL_BUTTON) && CanThrowLastUsedBall())
        {
            sAckBallUseBtn = FALSE;
            PlaySE(SE_SELECT);
            ArrowsChangeColorLastBallCycle(FALSE);
            TryHideLastUsedBall();
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_THROW_BALL, 0);
            PlayerBufferExecCompleted(battler);
        }
        return;
    }
#endif

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        TryHideLastUsedBall();

        switch (gActionSelectionCursor[battler])
        {
        case 0: // Top left
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_USE_MOVE, 0);
            break;
        case 1: // Top right
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_USE_ITEM, 0);
            break;
        case 2: // Bottom left
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_SWITCH, 0);
            break;
        case 3: // Bottom right
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_RUN, 0);
            break;
        }
        PlayerBufferExecCompleted(battler);
    }
    else if (JOY_NEW(DPAD_LEFT))
    {
        if (gActionSelectionCursor[battler] & 1) // if is B_ACTION_USE_ITEM or B_ACTION_RUN
        {
            PlaySE(SE_SELECT);
            ActionSelectionDestroyCursorAt(gActionSelectionCursor[battler]);
            gActionSelectionCursor[battler] ^= 1;
            ActionSelectionCreateCursorAt(gActionSelectionCursor[battler], 0);
        }
    }
    else if (JOY_NEW(DPAD_RIGHT))
    {
        if (!(gActionSelectionCursor[battler] & 1)) // if is B_ACTION_USE_MOVE or B_ACTION_SWITCH
        {
            PlaySE(SE_SELECT);
            ActionSelectionDestroyCursorAt(gActionSelectionCursor[battler]);
            gActionSelectionCursor[battler] ^= 1;
            ActionSelectionCreateCursorAt(gActionSelectionCursor[battler], 0);
        }
    }
    else if (JOY_NEW(DPAD_UP))
    {
        if (gActionSelectionCursor[battler] & 2) // if is B_ACTION_SWITCH or B_ACTION_RUN
        {
            PlaySE(SE_SELECT);
            ActionSelectionDestroyCursorAt(gActionSelectionCursor[battler]);
            gActionSelectionCursor[battler] ^= 2;
            ActionSelectionCreateCursorAt(gActionSelectionCursor[battler], 0);
        }
    }
    else if (JOY_NEW(DPAD_DOWN))
    {
        if (!(gActionSelectionCursor[battler] & 2)) // if is B_ACTION_USE_MOVE or B_ACTION_USE_ITEM
        {
            PlaySE(SE_SELECT);
            ActionSelectionDestroyCursorAt(gActionSelectionCursor[battler]);
            gActionSelectionCursor[battler] ^= 2;
            ActionSelectionCreateCursorAt(gActionSelectionCursor[battler], 0);
        }
    }
    else if (JOY_NEW(B_BUTTON) || gPlayerDpadHoldFrames > 59)
    {
        if ((gBattleTypeFlags & BATTLE_TYPE_DOUBLE)
         && GetBattlerPosition(battler) == B_POSITION_PLAYER_RIGHT
         && !IsCommanding(GetBattlerAtPosition(B_POSITION_PLAYER_LEFT))
         && !(gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(B_POSITION_PLAYER_LEFT)])
         && !(gBattleTypeFlags & BATTLE_TYPE_MULTI))
        {
            // Return item to bag if partner had selected one.
            if (gBattleResources->bufferA[battler][1] == B_ACTION_USE_ITEM)
            {
                AddBagItem(itemId, 1);
            }
            PlaySE(SE_SELECT);
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_CANCEL_PARTNER, 0);
            PlayerBufferExecCompleted(battler);
        }
        else if(!(gBattleTypeFlags & BATTLE_TYPE_TRAINER))
        {
            PlaySE(SE_SELECT);

            // Auto jump to run option
            switch (gActionSelectionCursor[battler])
            {
            case 3: // Bottom right
                BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_RUN, 0);
                PlayerBufferExecCompleted(battler);
                break;

            default: // Bottom left
                ActionSelectionDestroyCursorAt(gActionSelectionCursor[battler]);
                gActionSelectionCursor[battler] = 3;
                ActionSelectionCreateCursorAt(gActionSelectionCursor[battler], 0);
                break;
            }
        }
    }
    else if (JOY_NEW(START_BUTTON))
    {
        SwapHpBarsWithHpText();
    }
#if B_LAST_USED_BALL == TRUE && B_LAST_USED_BALL_CYCLE == FALSE
    else if (JOY_NEW(B_LAST_USED_BALL_BUTTON) && CanThrowLastUsedBall())
    {
        PlaySE(SE_SELECT);
        TryHideLastUsedBall();
        BtlController_EmitTwoReturnValues(battler, BUFFER_B, B_ACTION_THROW_BALL, 0);
        PlayerBufferExecCompleted(battler);
    }
#endif
}

// Kleen | Use one list for the visible buttons and the icon cursor.
// The highlighted move determines Z eligibility. A partner's queued
// action has already reserved its own gimmick before this menu opens.
u32 GetMoveGimmickOptions(u32 battler, u32 moveIndex)
{
    u32 choices = MOVE_GIMMICK_NONE;
    if (CanMegaEvolve(battler))
        choices |= MOVE_GIMMICK_MEGA;
    if (CanUltraBurst(battler))
        choices |= MOVE_GIMMICK_BURST;
    if (IsZMoveUsable(battler, moveIndex))
        choices |= MOVE_GIMMICK_Z;
    if (CanDynamax(battler))
        choices |= MOVE_GIMMICK_MAX;
    if (CanTerastallize(battler))
        choices |= MOVE_GIMMICK_TERA;

    // Keep the original controller priority when neither tweak applies.
    return CanChooseBattleGimmick(battler) ? choices : choices & -choices;
}

static u32 SelectedMoveGimmick(void)
{
    if (gBattleStruct->mega.playerSelect)
        return MOVE_GIMMICK_MEGA;
    if (gBattleStruct->burst.playerSelect)
        return MOVE_GIMMICK_BURST;
    if (gBattleStruct->zmove.viewing)
        return MOVE_GIMMICK_Z;
    if (gBattleStruct->dynamax.playerSelect)
        return MOVE_GIMMICK_MAX;
    if (gBattleStruct->tera.playerSelect)
        return MOVE_GIMMICK_TERA;
    return MOVE_GIMMICK_NONE;
}

// Selecting a preview never reserves a use. Clear all other previews
// together so Max targeting and Tera typing cannot leak across choices.
static void SelectMoveGimmick(u32 choice)
{
    gBattleStruct->mega.playerSelect = choice == MOVE_GIMMICK_MEGA;
    gBattleStruct->burst.playerSelect = choice == MOVE_GIMMICK_BURST;
    gBattleStruct->zmove.viewing = choice == MOVE_GIMMICK_Z;
    gBattleStruct->dynamax.playerSelect = choice == MOVE_GIMMICK_MAX;
    gBattleStruct->tera.playerSelect = choice == MOVE_GIMMICK_TERA;
}

// Kleen | The cursor is temporary. Browsing never changes a move, its
// targets or the confirmed gimmick. Zero means the move grid owns input.
u32 UpdateMoveGimmickMenu(u32 battler, u32 options, u8 *cursor, u16 keys)
{
    u32 active = SelectedMoveGimmick();
    u32 focus = *cursor;

    if (!focus)
    {
        if (keys & B_BUTTON)
        {
            if (!active || (!CanChooseBattleGimmick(battler) && active != MOVE_GIMMICK_Z))
                return GIMMICK_INPUT_NONE;
            SelectMoveGimmick(MOVE_GIMMICK_NONE);
            return GIMMICK_INPUT_APPLY;
        }
        if (!(keys & START_BUTTON) || !options)
            return GIMMICK_INPUT_NONE;

        // The original one-button toggle remains available with the tweak off.
        if (!CanChooseBattleGimmick(battler))
        {
            SelectMoveGimmick(active ? MOVE_GIMMICK_NONE : options & -options);
            return GIMMICK_INPUT_APPLY;
        }
        *cursor = (active & options) ? active : options & -options;
        return GIMMICK_INPUT_FOCUS;
    }

    if ((keys & (B_BUTTON | START_BUTTON)) || !(focus & options))
    {
        *cursor = MOVE_GIMMICK_NONE;
        return GIMMICK_INPUT_CANCEL;
    }
    if (keys & A_BUTTON)
    {
        SelectMoveGimmick(focus == active ? MOVE_GIMMICK_NONE : focus);
        *cursor = MOVE_GIMMICK_NONE;
        return GIMMICK_INPUT_APPLY;
    }
    if (keys & (DPAD_LEFT | DPAD_RIGHT))
    {
        // Skip unavailable choices and wrap, including the single-icon case.
        do
        {
            if (keys & DPAD_LEFT)
                focus = focus == MOVE_GIMMICK_MEGA ? MOVE_GIMMICK_TERA : focus >> 1;
            else
                focus = focus == MOVE_GIMMICK_TERA ? MOVE_GIMMICK_MEGA : focus << 1;
        } while (!(focus & options));
        if (focus != *cursor)
        {
            *cursor = focus;
            return GIMMICK_INPUT_FOCUS;
        }
    }
    return GIMMICK_INPUT_NONE;
}

// Kleen | Reflow only when the highlighted move gains or loses Z.
// The other icons keep their palettes and the selected preview. Copy their
// slide progress so Z never slides through its neighbour on insertion.
static void LayoutMoveGimmickButtons(u32 options)
{
    u32 column = (options & (options - 1)) ? 1 : 0;
    u8 anchor = SPRITE_NONE;
    if (options & MOVE_GIMMICK_TERA)
        SetBattleTriggerColumn(anchor = gBattleStruct->tera.triggerSpriteId, column++);
    if (options & MOVE_GIMMICK_MAX)
        SetBattleTriggerColumn(anchor = gBattleStruct->dynamax.triggerSpriteId, column++);
    if (options & MOVE_GIMMICK_Z)
        SetBattleTriggerColumn(gBattleStruct->zmove.triggerSpriteId, column++);
    if (options & MOVE_GIMMICK_BURST)
        SetBattleTriggerColumn(anchor = gBattleStruct->burst.triggerSpriteId, column++);
    if (options & MOVE_GIMMICK_MEGA)
        SetBattleTriggerColumn(anchor = gBattleStruct->mega.triggerSpriteId, column);
    if ((options & MOVE_GIMMICK_Z) && anchor < MAX_SPRITES && gBattleStruct->zmove.triggerSpriteId < MAX_SPRITES)
        gSprites[gBattleStruct->zmove.triggerSpriteId].data[2] = gSprites[anchor].data[2];
}

static void UpdateMoveGimmickButtons(u32 battler)
{
    u32 slot = gMoveSelectionCursor[battler];
    bool32 hadZ = gBattleStruct->zmove.viable;
    if (TryChangeZIndicator(battler, slot) != hadZ && FlexibleZCrystals())
        LayoutMoveGimmickButtons(GetMoveGimmickOptions(battler, slot));
}

static void RefreshGimmickIcons(u32 battler, u32 options, u32 cursor)
{
    u32 active = SelectedMoveGimmick();
    if (options & MOVE_GIMMICK_MEGA)
        SetBattleTriggerState(gBattleStruct->mega.triggerSpriteId, active == MOVE_GIMMICK_MEGA, cursor == MOVE_GIMMICK_MEGA);
    if (options & MOVE_GIMMICK_BURST)
        SetBattleTriggerState(gBattleStruct->burst.triggerSpriteId, active == MOVE_GIMMICK_BURST, cursor == MOVE_GIMMICK_BURST);
    if ((options & MOVE_GIMMICK_Z) && CanChooseBattleGimmick(battler))
        SetBattleTriggerState(gBattleStruct->zmove.triggerSpriteId, active == MOVE_GIMMICK_Z, cursor == MOVE_GIMMICK_Z);
    if (options & MOVE_GIMMICK_MAX)
        SetBattleTriggerState(gBattleStruct->dynamax.triggerSpriteId, active == MOVE_GIMMICK_MAX, cursor == MOVE_GIMMICK_MAX);
    if (options & MOVE_GIMMICK_TERA)
        SetBattleTriggerState(gBattleStruct->tera.triggerSpriteId, active == MOVE_GIMMICK_TERA, cursor == MOVE_GIMMICK_TERA);
}

static void HandleInputChooseGimmick(u32 battler);

static void RedrawMoveChoices(u32 battler)
{
    MoveSelectionDisplayMoveNames(battler);
    MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
    MoveSelectionDisplayPpNumber(battler);
    MoveSelectionDisplayMoveType(battler);
}

static bool32 HandleGimmickKey(u32 battler, u16 keys)
{
    u32 slot = gMoveSelectionCursor[battler];
    u32 options = GetMoveGimmickOptions(battler, slot);
    bool32 browsing = gBattlerControllerFuncs[battler] == HandleInputChooseGimmick;
    u8 cursor = browsing ? gMultiUsePlayerCursor : MOVE_GIMMICK_NONE;
    u32 action = UpdateMoveGimmickMenu(battler, options, &cursor, keys);
    if (action == GIMMICK_INPUT_NONE)
        return FALSE;

    gPlayerDpadHoldFrames = 0;
    gMultiUsePlayerCursor = cursor;
    RefreshGimmickIcons(battler, options, cursor);
    if (action == GIMMICK_INPUT_FOCUS)
    {
        // A Z preview always occupies the top-left window, regardless
        // of which of the four base moves the player originally chose.
        if (!browsing)
            MoveSelectionDestroyCursorAt(gBattleStruct->zmove.viewing ? 0 : slot);
        gBattlerControllerFuncs[battler] = HandleInputChooseGimmick;
    }
    else
    {
        gBattlerControllerFuncs[battler] = HandleInputChooseMove;
        if (action == GIMMICK_INPUT_CANCEL)
            MoveSelectionCreateCursorAt(gBattleStruct->zmove.viewing ? 0 : slot, 0);
        else if (gBattleStruct->zmove.viewing)
        {
            const struct ChooseMoveStruct *info = (const struct ChooseMoveStruct *)&gBattleResources->bufferA[battler][4];
            // The Z preview plays the confirmation sound itself.
            MoveSelectionDisplayZMove(ResolveZMove(battler, info->moves[slot]), battler);
            return TRUE;
        }
        else
            RedrawMoveChoices(battler);
    }
    PlaySE(SE_SELECT);
    return TRUE;
}

static void HandleInputChooseGimmick(u32 battler)
{
    if (JOY_NEW(A_BUTTON | B_BUTTON | START_BUTTON | DPAD_LEFT | DPAD_RIGHT))
        HandleGimmickKey(battler, gMain.newKeys);
}

// Kleen | Single targets, spread previews and immediate moves must all
// submit the same one selection. Z-Moves were queued when A was pressed.
static void EmitSelectedMove(u32 battler)
{
    u32 choice = gMoveSelectionCursor[battler] | (gMultiUsePlayerCursor << 8);
    switch (SelectedMoveGimmick())
    {
    case MOVE_GIMMICK_MEGA:  choice |= RET_MEGA_EVOLUTION; break;
    case MOVE_GIMMICK_BURST: choice |= RET_ULTRA_BURST; break;
    case MOVE_GIMMICK_MAX:   choice |= RET_DYNAMAX; break;
    case MOVE_GIMMICK_TERA:  choice |= RET_TERASTAL; break;
    }
    BtlController_EmitTwoReturnValues(battler, BUFFER_B, 10, choice);
    SelectMoveGimmick(MOVE_GIMMICK_NONE);
}

static void CancelTargetSelection(u32 battler)
{
    if (gBattleStruct->zmove.toBeUsed[battler] != MOVE_NONE)  /* POWERED_MOVE_RULES */
    {
        struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
        ClearQueuedZMove(battler);
        GetUsableZMoves(battler, moveInfo->moves);
        // Kleen | B at the target step releases only the reservation.
        // Leave the preview in place so A can requeue the same Z-Move.
        if (CanChooseBattleGimmick(battler) && IsZMoveUsable(battler, gMoveSelectionCursor[battler]))
            SelectMoveGimmick(MOVE_GIMMICK_Z);
        else
            RedrawMoveChoices(battler);
    }
    gPlayerDpadHoldFrames = 0;
    gBattlerControllerFuncs[battler] = HandleInputChooseMove;
    DoBounceEffect(battler, BOUNCE_HEALTHBOX, 7, 1);
    DoBounceEffect(battler, BOUNCE_MON, 7, 1);
}

static void HandleInputChooseTarget(u32 battler)
{
    s32 i;
    static const u8 identities[MAX_BATTLERS_COUNT] = {B_POSITION_PLAYER_LEFT, B_POSITION_PLAYER_RIGHT, B_POSITION_OPPONENT_RIGHT, B_POSITION_OPPONENT_LEFT};
    u16 move = gBattleMons[battler].moves[gMoveSelectionCursor[battler]];
    u16 moveTarget = GetMoveTargetForSelection(battler, move);

    DoBounceEffect(gMultiUsePlayerCursor, BOUNCE_HEALTHBOX, 15, 1);
    for (i = 0; i < gBattlersCount; i++)
    {
        if (i != gMultiUsePlayerCursor)
            EndBounceEffect(i, BOUNCE_HEALTHBOX);
    }

    if (JOY_HELD(DPAD_ANY) && gSaveBlockPlayerPtr->optionsButtonMode == OPTIONS_BUTTON_MODE_L_EQUALS_A)  /* FOUR_SAVE_BLOCKS */
        gPlayerDpadHoldFrames++;
    else
        gPlayerDpadHoldFrames = 0;

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_HideAsMoveTarget;
        EmitSelectedMove(battler);
        EndBounceEffect(gMultiUsePlayerCursor, BOUNCE_HEALTHBOX);
        TryHideLastUsedBall();
        HideTriggerSprites();
        PlayerBufferExecCompleted(battler);
    }
    else if (JOY_NEW(B_BUTTON) || gPlayerDpadHoldFrames > 59)
    {
        PlaySE(SE_SELECT);
        gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_HideAsMoveTarget;
        CancelTargetSelection(battler);
        EndBounceEffect(gMultiUsePlayerCursor, BOUNCE_HEALTHBOX);
    }
    else if (JOY_NEW(DPAD_LEFT | DPAD_UP))
    {
        PlaySE(SE_SELECT);
        gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_HideAsMoveTarget;

        if (moveTarget == (MOVE_TARGET_USER | MOVE_TARGET_ALLY))
        {
            gMultiUsePlayerCursor ^= BIT_FLANK;
        }
        else
        {
            do
            {
                u8 currSelIdentity = GetBattlerPosition(gMultiUsePlayerCursor);

                for (i = 0; i < MAX_BATTLERS_COUNT; i++)
                {
                    if (currSelIdentity == identities[i])
                        break;
                }
                do
                {
                    if (--i < 0)
                        i = MAX_BATTLERS_COUNT - 1;
                    gMultiUsePlayerCursor = GetBattlerAtPosition(identities[i]);
                } while (gMultiUsePlayerCursor == gBattlersCount);

                i = 0;
                switch (GetBattlerPosition(gMultiUsePlayerCursor))
                {
                case B_POSITION_PLAYER_LEFT:
                case B_POSITION_PLAYER_RIGHT:
                    if (battler != gMultiUsePlayerCursor)
                        i++;
                    else if (moveTarget & MOVE_TARGET_USER_OR_SELECTED)
                        i++;
                    break;
                case B_POSITION_OPPONENT_LEFT:
                case B_POSITION_OPPONENT_RIGHT:
                    i++;
                    break;
                }

                if (gAbsentBattlerFlags & gBitTable[gMultiUsePlayerCursor]
                 || !CanTargetBattler(battler, gMultiUsePlayerCursor, move))
                    i = 0;
            } while (i == 0);
        }
        gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_ShowAsMoveTarget;
    }
    else if (JOY_NEW(DPAD_RIGHT | DPAD_DOWN))
    {
        PlaySE(SE_SELECT);
        gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_HideAsMoveTarget;

        if (moveTarget == (MOVE_TARGET_USER | MOVE_TARGET_ALLY))
        {
            gMultiUsePlayerCursor ^= BIT_FLANK;
        }
        else
        {
            do
            {
                u8 currSelIdentity = GetBattlerPosition(gMultiUsePlayerCursor);

                for (i = 0; i < MAX_BATTLERS_COUNT; i++)
                {
                    if (currSelIdentity == identities[i])
                        break;
                }
                do
                {
                    if (++i > 3)
                        i = 0;
                    gMultiUsePlayerCursor = GetBattlerAtPosition(identities[i]);
                } while (gMultiUsePlayerCursor == gBattlersCount);

                i = 0;
                switch (GetBattlerPosition(gMultiUsePlayerCursor))
                {
                case B_POSITION_PLAYER_LEFT:
                case B_POSITION_PLAYER_RIGHT:
                    if (battler != gMultiUsePlayerCursor)
                        i++;
                    else if (moveTarget & MOVE_TARGET_USER_OR_SELECTED)
                        i++;
                    break;
                case B_POSITION_OPPONENT_LEFT:
                case B_POSITION_OPPONENT_RIGHT:
                    i++;
                    break;
                }

                if (gAbsentBattlerFlags & gBitTable[gMultiUsePlayerCursor]
                 || !CanTargetBattler(battler, gMultiUsePlayerCursor, move))
                    i = 0;
            } while (i == 0);
        }

        gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_ShowAsMoveTarget;
    }
}

static void HideAllTargets(void)
{
    s32 i;
    for (i = 0; i < MAX_BATTLERS_COUNT; i++)
    {
        if (IsBattlerAlive(i) && gBattleSpritesDataPtr->healthBoxesData[i].healthboxIsBouncing)
        {
            gSprites[gBattlerSpriteIds[i]].callback = SpriteCB_HideAsMoveTarget;
            EndBounceEffect(i, BOUNCE_HEALTHBOX);
        }
    }
}

static void HideShownTargets(u32 battler)
{
    s32 i;
    for (i = 0; i < MAX_BATTLERS_COUNT; i++)
    {
        if (IsBattlerAlive(i) && gBattleSpritesDataPtr->healthBoxesData[i].healthboxIsBouncing && i != battler)
        {
            gSprites[gBattlerSpriteIds[i]].callback = SpriteCB_HideAsMoveTarget;
            EndBounceEffect(i, BOUNCE_HEALTHBOX);
        }
    }
}

static void HandleInputShowEntireFieldTargets(u32 battler)
{
    if (JOY_HELD(DPAD_ANY) && gSaveBlockPlayerPtr->optionsButtonMode == OPTIONS_BUTTON_MODE_L_EQUALS_A)  /* FOUR_SAVE_BLOCKS */
        gPlayerDpadHoldFrames++;
    else
        gPlayerDpadHoldFrames = 0;

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        HideAllTargets();
        EmitSelectedMove(battler);
        HideTriggerSprites();
        PlayerBufferExecCompleted(battler);
    }
    else if (JOY_NEW(B_BUTTON) || gPlayerDpadHoldFrames > 59)
    {
        PlaySE(SE_SELECT);
        HideAllTargets();
        CancelTargetSelection(battler);
    }
}

static void HandleInputShowTargets(u32 battler)
{
    if (JOY_HELD(DPAD_ANY) && gSaveBlockPlayerPtr->optionsButtonMode == OPTIONS_BUTTON_MODE_L_EQUALS_A)  /* FOUR_SAVE_BLOCKS */
        gPlayerDpadHoldFrames++;
    else
        gPlayerDpadHoldFrames = 0;

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        HideShownTargets(battler);
        EmitSelectedMove(battler);
        HideTriggerSprites();
        TryHideLastUsedBall();
        PlayerBufferExecCompleted(battler);
    }
    else if (JOY_NEW(B_BUTTON) || gPlayerDpadHoldFrames > 59)
    {
        PlaySE(SE_SELECT);
        HideShownTargets(battler);
        CancelTargetSelection(battler);
    }
}

static void TryShowAsTarget(u32 battler)
{
    if (IsBattlerAlive(battler))
    {
        DoBounceEffect(battler, BOUNCE_HEALTHBOX, 15, 1);
        gSprites[gBattlerSpriteIds[battler]].callback = SpriteCB_ShowAsMoveTarget;
    }
}

// Kleen | Use the same target rules on entry and when moving the cursor.
// Pending Stellar form belongs to the preview only, not the live battler.
u32 GetMoveTargetForSelection(u32 battler, u16 move)
{
    if (IsDynamaxed(battler) || gBattleStruct->dynamax.playerSelect)
        move = GetMaxMoveForSelection(battler, move);
    else
        move = GetZMoveForAction(move, gBattleStruct->zmove.toBeUsed[battler]);

    if (move == MOVE_TERA_STARSTORM && gBattleStruct->tera.playerSelect
        && gBattleMons[battler].species == SPECIES_TERAPAGOS_TERASTAL)
        return MOVE_TARGET_BOTH;
    return GetBattlerMoveTargetType(battler, move);
}

static void HandleInputChooseMove(u32 battler)
{
    u16 moveTarget;
    u32 canSelectTarget = 0;
    struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);

    if (JOY_HELD(DPAD_ANY) && gSaveBlockPlayerPtr->optionsButtonMode == OPTIONS_BUTTON_MODE_L_EQUALS_A)  /* FOUR_SAVE_BLOCKS */
        gPlayerDpadHoldFrames++;
    else
        gPlayerDpadHoldFrames = 0;

    if (JOY_NEW(A_BUTTON))
    {
        u16 chosenMove = moveInfo->moves[gMoveSelectionCursor[battler]];
        PlaySE(SE_SELECT);
        if (gBattleStruct->zmove.viewing)
        {
            QueueZMove(battler, chosenMove);
            gBattleStruct->zmove.viewing = FALSE;
        }
        moveTarget = GetMoveTargetForSelection(battler, chosenMove);

        if (moveTarget & MOVE_TARGET_USER)
            gMultiUsePlayerCursor = battler;
        else
            gMultiUsePlayerCursor = GetBattlerAtPosition(BATTLE_OPPOSITE(GetBattlerSide(battler)));

        if (!gBattleResources->bufferA[battler][1]) // not a double battle
        {
            if (moveTarget & MOVE_TARGET_USER_OR_SELECTED && !gBattleResources->bufferA[battler][2])
                canSelectTarget = 1;
        }
        else // double battle
        {
            if (!(moveTarget & (MOVE_TARGET_RANDOM | MOVE_TARGET_BOTH | MOVE_TARGET_DEPENDS | MOVE_TARGET_FOES_AND_ALLY | MOVE_TARGET_OPPONENTS_FIELD | MOVE_TARGET_USER | MOVE_TARGET_ALLY)))
                canSelectTarget = 1; // either selected or user
            if (moveTarget == (MOVE_TARGET_USER | MOVE_TARGET_ALLY) && IsBattlerAlive(BATTLE_PARTNER(battler)))
                canSelectTarget = 1;

            if (moveInfo->currentPp[gMoveSelectionCursor[battler]] == 0)
            {
                canSelectTarget = 0;
            }
            else if (!(moveTarget & (MOVE_TARGET_USER | MOVE_TARGET_USER_OR_SELECTED)) && CountAliveMonsInBattle(BATTLE_ALIVE_EXCEPT_BATTLER, battler) <= 1)
            {
                gMultiUsePlayerCursor = GetDefaultMoveTarget(battler);
                canSelectTarget = 0;
            }

            if (B_SHOW_TARGETS == TRUE)
            {
                // Show all available targets for multi-target moves
                if ((moveTarget & MOVE_TARGET_ALL_BATTLERS) == MOVE_TARGET_ALL_BATTLERS)
                {
                    u32 i = 0;
                    for (i = 0; i < gBattlersCount; i++)
                        TryShowAsTarget(i);

                    canSelectTarget = 3;
                }
                else if (moveTarget & (MOVE_TARGET_OPPONENTS_FIELD | MOVE_TARGET_BOTH | MOVE_TARGET_FOES_AND_ALLY))
                {
                    TryShowAsTarget(gMultiUsePlayerCursor);
                    TryShowAsTarget(BATTLE_PARTNER(gMultiUsePlayerCursor));
                    if (moveTarget & MOVE_TARGET_FOES_AND_ALLY)
                        TryShowAsTarget(BATTLE_PARTNER(battler));
                    canSelectTarget = 2;
                }
            }
        }

        switch (canSelectTarget)
        {
        case 0:
        default:
            EmitSelectedMove(battler);
            HideTriggerSprites();
            TryHideLastUsedBall();
            PlayerBufferExecCompleted(battler);
            break;
        case 1:
            gBattlerControllerFuncs[battler] = HandleInputChooseTarget;

            if (moveTarget & (MOVE_TARGET_USER | MOVE_TARGET_USER_OR_SELECTED))
                gMultiUsePlayerCursor = battler;
            else if ((gAbsentBattlerFlags & gBitTable[GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT)])
                  || IsCommanding(GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT)))
                gMultiUsePlayerCursor = GetBattlerAtPosition(B_POSITION_OPPONENT_RIGHT);
            else
                gMultiUsePlayerCursor = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);

            gSprites[gBattlerSpriteIds[gMultiUsePlayerCursor]].callback = SpriteCB_ShowAsMoveTarget;
            break;
        case 2:
            gBattlerControllerFuncs[battler] = HandleInputShowTargets;
            break;
        case 3: // Entire field
            gBattlerControllerFuncs[battler] = HandleInputShowEntireFieldTargets;
            break;
        }
    }
    else if (JOY_NEW(B_BUTTON) || gPlayerDpadHoldFrames > 59)
    {
        if (HandleGimmickKey(battler, B_BUTTON))
            return;
        PlaySE(SE_SELECT);
        SelectMoveGimmick(MOVE_GIMMICK_NONE);
        ClearQueuedZMove(battler);  /* POWERED_MOVE_RULES */
        gBattleStruct->zmove.viable = FALSE;
        BtlController_EmitTwoReturnValues(battler, BUFFER_B, 10, 0xFFFF);
        HideTriggerSprites();
        PlayerBufferExecCompleted(battler);
    }
    else if (JOY_NEW(DPAD_LEFT) && !gBattleStruct->zmove.viewing)
    {
        if (gMoveSelectionCursor[battler] & 1)
        {
            MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
            gMoveSelectionCursor[battler] ^= 1;
            PlaySE(SE_SELECT);
            MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
            MoveSelectionDisplayPpNumber(battler);
            MoveSelectionDisplayMoveType(battler);
            UpdateMoveGimmickButtons(battler);
        }
    }
    else if (JOY_NEW(DPAD_RIGHT) && !gBattleStruct->zmove.viewing)
    {
        if (!(gMoveSelectionCursor[battler] & 1)
         && (gMoveSelectionCursor[battler] ^ 1) < gNumberOfMovesToChoose)
        {
            MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
            gMoveSelectionCursor[battler] ^= 1;
            PlaySE(SE_SELECT);
            MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
            MoveSelectionDisplayPpNumber(battler);
            MoveSelectionDisplayMoveType(battler);
            UpdateMoveGimmickButtons(battler);
        }
    }
    else if (JOY_NEW(DPAD_UP) && !gBattleStruct->zmove.viewing)
    {
        if (gMoveSelectionCursor[battler] & 2)
        {
            MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
            gMoveSelectionCursor[battler] ^= 2;
            PlaySE(SE_SELECT);
            MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
            MoveSelectionDisplayPpNumber(battler);
            MoveSelectionDisplayMoveType(battler);
            UpdateMoveGimmickButtons(battler);
        }
    }
    else if (JOY_NEW(DPAD_DOWN) && !gBattleStruct->zmove.viewing)
    {
        if (!(gMoveSelectionCursor[battler] & 2)
         && (gMoveSelectionCursor[battler] ^ 2) < gNumberOfMovesToChoose)
        {
            MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
            gMoveSelectionCursor[battler] ^= 2;
            PlaySE(SE_SELECT);
            MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
            MoveSelectionDisplayPpNumber(battler);
            MoveSelectionDisplayMoveType(battler);
            UpdateMoveGimmickButtons(battler);
        }
    }
    else if (JOY_NEW(SELECT_BUTTON) && !gBattleStruct->zmove.viewing)
    {
        if (gNumberOfMovesToChoose > 1 && !(gBattleTypeFlags & BATTLE_TYPE_LINK))
        {
            MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 29);

            if (gMoveSelectionCursor[battler] != 0)
                gMultiUsePlayerCursor = 0;
            else
                gMultiUsePlayerCursor = gMoveSelectionCursor[battler] + 1;

            MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 27);
            BattlePutTextOnWindow(gText_BattleSwitchWhich, B_WIN_SWITCH_PROMPT);
            gBattlerControllerFuncs[battler] = HandleMoveSwitching;
        }
    }
    else if (JOY_NEW(START_BUTTON))
    {
        HandleGimmickKey(battler, START_BUTTON);
    }
}

static u32 UNUSED HandleMoveInputUnused(u32 battler)
{
    u32 var = 0;

    if (JOY_NEW(A_BUTTON))
    {
        PlaySE(SE_SELECT);
        var = 1;
    }
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        gBattle_BG0_X = 0;
        gBattle_BG0_Y = DISPLAY_HEIGHT * 2;
        var = 0xFF;
    }
    if (JOY_NEW(DPAD_LEFT) && gMoveSelectionCursor[battler] & 1)
    {
        MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
        gMoveSelectionCursor[battler] ^= 1;
        PlaySE(SE_SELECT);
        MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
    }
    if (JOY_NEW(DPAD_RIGHT) && !(gMoveSelectionCursor[battler] & 1)
        && (gMoveSelectionCursor[battler] ^ 1) < gNumberOfMovesToChoose)
    {
        MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
        gMoveSelectionCursor[battler] ^= 1;
        PlaySE(SE_SELECT);
        MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
    }
    if (JOY_NEW(DPAD_UP) && gMoveSelectionCursor[battler] & 2)
    {
        MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
        gMoveSelectionCursor[battler] ^= 2;
        PlaySE(SE_SELECT);
        MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
    }
    if (JOY_NEW(DPAD_DOWN) && !(gMoveSelectionCursor[battler] & 2)
        && (gMoveSelectionCursor[battler] ^ 2) < gNumberOfMovesToChoose)
    {
        MoveSelectionDestroyCursorAt(gMoveSelectionCursor[battler]);
        gMoveSelectionCursor[battler] ^= 2;
        PlaySE(SE_SELECT);
        MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
    }

    return var;
}

// Kleen | Fight can open during Encore to allow a gimmick. SELECT must
// keep the lock, copied moves and Last Resort history on the same moves.
static void SwapMoveSlotState(u32 battler, u32 first, u32 second)
{
    struct DisableStruct *state = &gDisableStructs[battler];
    u32 slots = gBitTable[first] | gBitTable[second];

    if (state->encoredMove != MOVE_NONE)
    {
        if (state->encoredMovePos == first)
            state->encoredMovePos = second;
        else if (state->encoredMovePos == second)
            state->encoredMovePos = first;
    }

    // Flip both bits only when exactly one of the slots was marked.
    if ((state->mimickedMoves & slots) != 0 && (state->mimickedMoves & slots) != slots)
        state->mimickedMoves ^= slots;
    if ((state->usedMoves & slots) != 0 && (state->usedMoves & slots) != slots)
        state->usedMoves ^= slots;
}

static void HandleMoveSwitching(u32 battler)
{
    u8 perMovePPBonuses[MAX_MON_MOVES];
    struct ChooseMoveStruct moveStruct;
    u8 totalPPBonuses;

    if (JOY_NEW(A_BUTTON | SELECT_BUTTON))
    {
        struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
        PlaySE(SE_SELECT);

        if (gMoveSelectionCursor[battler] != gMultiUsePlayerCursor)
        {
            struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
            s32 i;

            // swap moves and pp
            i = moveInfo->moves[gMoveSelectionCursor[battler]];
            moveInfo->moves[gMoveSelectionCursor[battler]] = moveInfo->moves[gMultiUsePlayerCursor];
            moveInfo->moves[gMultiUsePlayerCursor] = i;

            i = moveInfo->currentPp[gMoveSelectionCursor[battler]];
            moveInfo->currentPp[gMoveSelectionCursor[battler]] = moveInfo->currentPp[gMultiUsePlayerCursor];
            moveInfo->currentPp[gMultiUsePlayerCursor] = i;

            i = moveInfo->maxPp[gMoveSelectionCursor[battler]];
            moveInfo->maxPp[gMoveSelectionCursor[battler]] = moveInfo->maxPp[gMultiUsePlayerCursor];
            moveInfo->maxPp[gMultiUsePlayerCursor] = i;

            SwapMoveSlotState(battler, gMoveSelectionCursor[battler], gMultiUsePlayerCursor);

            MoveSelectionDisplayMoveNames(battler);

            for (i = 0; i < MAX_MON_MOVES; i++)
                perMovePPBonuses[i] = (gBattleMons[battler].ppBonuses & (3 << (i * 2))) >> (i * 2);

            totalPPBonuses = perMovePPBonuses[gMoveSelectionCursor[battler]];
            perMovePPBonuses[gMoveSelectionCursor[battler]] = perMovePPBonuses[gMultiUsePlayerCursor];
            perMovePPBonuses[gMultiUsePlayerCursor] = totalPPBonuses;

            totalPPBonuses = 0;
            for (i = 0; i < MAX_MON_MOVES; i++)
                totalPPBonuses |= perMovePPBonuses[i] << (i * 2);

            gBattleMons[battler].ppBonuses = totalPPBonuses;

            for (i = 0; i < MAX_MON_MOVES; i++)
            {
                gBattleMons[battler].moves[i] = moveInfo->moves[i];
                gBattleMons[battler].pp[i] = moveInfo->currentPp[i];
            }

            if (!(gBattleMons[battler].status2 & STATUS2_TRANSFORMED))
            {
                for (i = 0; i < MAX_MON_MOVES; i++)
                {
                    moveStruct.moves[i] = GetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_MOVE1 + i, NULL);  /* MON_DATA_ACCESS */
                    moveStruct.currentPp[i] = GetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_PP1 + i, NULL);
                }

                totalPPBonuses = GetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_PP_BONUSES, NULL);
                for (i = 0; i < MAX_MON_MOVES; i++)
                    perMovePPBonuses[i] = (totalPPBonuses & (3 << (i * 2))) >> (i * 2);

                i = moveStruct.moves[gMoveSelectionCursor[battler]];
                moveStruct.moves[gMoveSelectionCursor[battler]] = moveStruct.moves[gMultiUsePlayerCursor];
                moveStruct.moves[gMultiUsePlayerCursor] = i;

                i = moveStruct.currentPp[gMoveSelectionCursor[battler]];
                moveStruct.currentPp[gMoveSelectionCursor[battler]] = moveStruct.currentPp[gMultiUsePlayerCursor];
                moveStruct.currentPp[gMultiUsePlayerCursor] = i;

                totalPPBonuses = perMovePPBonuses[gMoveSelectionCursor[battler]];
                perMovePPBonuses[gMoveSelectionCursor[battler]] = perMovePPBonuses[gMultiUsePlayerCursor];
                perMovePPBonuses[gMultiUsePlayerCursor] = totalPPBonuses;

                totalPPBonuses = 0;
                for (i = 0; i < MAX_MON_MOVES; i++)
                    totalPPBonuses |= perMovePPBonuses[i] << (i * 2);

                for (i = 0; i < MAX_MON_MOVES; i++)
                {
                    SetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_MOVE1 + i, &moveStruct.moves[i]);
                    SetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_PP1 + i, &moveStruct.currentPp[i]);
                }

                SetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_PP_BONUSES, &totalPPBonuses);
            }
        }

        gBattlerControllerFuncs[battler] = HandleInputChooseMove;
        gMoveSelectionCursor[battler] = gMultiUsePlayerCursor;
        MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
        MoveSelectionDisplayPpString(battler);
        MoveSelectionDisplayPpNumber(battler);
        MoveSelectionDisplayMoveType(battler);
        GetUsableZMoves(battler, moveInfo->moves);
        UpdateMoveGimmickButtons(battler);
    }
    else if (JOY_NEW(B_BUTTON | SELECT_BUTTON))
    {
        PlaySE(SE_SELECT);
        MoveSelectionDestroyCursorAt(gMultiUsePlayerCursor);
        MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
        gBattlerControllerFuncs[battler] = HandleInputChooseMove;
        MoveSelectionDisplayPpString(battler);
        MoveSelectionDisplayPpNumber(battler);
        MoveSelectionDisplayMoveType(battler);
    }
    else if (JOY_NEW(DPAD_LEFT))
    {
        if (gMultiUsePlayerCursor & 1)
        {
            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 29);
            else
                MoveSelectionDestroyCursorAt(gMultiUsePlayerCursor);

            gMultiUsePlayerCursor ^= 1;
            PlaySE(SE_SELECT);

            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 0);
            else
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 27);
        }
    }
    else if (JOY_NEW(DPAD_RIGHT))
    {
        if (!(gMultiUsePlayerCursor & 1) && (gMultiUsePlayerCursor ^ 1) < gNumberOfMovesToChoose)
        {
            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 29);
            else
                MoveSelectionDestroyCursorAt(gMultiUsePlayerCursor);

            gMultiUsePlayerCursor ^= 1;
            PlaySE(SE_SELECT);

            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 0);
            else
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 27);
        }
    }
    else if (JOY_NEW(DPAD_UP))
    {
        if (gMultiUsePlayerCursor & 2)
        {
            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 29);
            else
                MoveSelectionDestroyCursorAt(gMultiUsePlayerCursor);

            gMultiUsePlayerCursor ^= 2;
            PlaySE(SE_SELECT);

            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 0);
            else
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 27);
        }
    }
    else if (JOY_NEW(DPAD_DOWN))
    {
        if (!(gMultiUsePlayerCursor & 2) && (gMultiUsePlayerCursor ^ 2) < gNumberOfMovesToChoose)
        {
            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 29);
            else
                MoveSelectionDestroyCursorAt(gMultiUsePlayerCursor);

            gMultiUsePlayerCursor ^= 2;
            PlaySE(SE_SELECT);

            if (gMultiUsePlayerCursor == gMoveSelectionCursor[battler])
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 0);
            else
                MoveSelectionCreateCursorAt(gMultiUsePlayerCursor, 27);
        }
    }
}

static void SetLinkBattleEndCallbacks(u32 battler)
{
    if (gWirelessCommType == 0)
    {
        if (gReceivedRemoteLinkPlayers == 0)
        {
            m4aSongNumStop(SE_LOW_HEALTH);
            gMain.inBattle = FALSE;
            gMain.callback1 = gPreBattleCallback1;
            SetMainCallback2(CB2_InitEndLinkBattle);
            FreeAllWindowBuffers();
        }
    }
    else
    {
        if (IsLinkTaskFinished())
        {
            m4aSongNumStop(SE_LOW_HEALTH);
            gMain.inBattle = FALSE;
            gMain.callback1 = gPreBattleCallback1;
            SetMainCallback2(CB2_InitEndLinkBattle);
            FreeAllWindowBuffers();
        }
    }
}

// Despite handling link battles separately, this is only ever used by link battles
void SetBattleEndCallbacks(u32 battler)
{
    if (!gPaletteFade.active)
    {
        if (gBattleTypeFlags & BATTLE_TYPE_LINK)
        {
            if (IsLinkTaskFinished())
            {
                if (gWirelessCommType == 0)
                    SetCloseLinkCallback();
                else
                    SetLinkStandbyCallback();

                gBattlerControllerFuncs[battler] = SetLinkBattleEndCallbacks;
            }
        }
        else
        {
            m4aSongNumStop(SE_LOW_HEALTH);
            gMain.inBattle = FALSE;
            gMain.callback1 = gPreBattleCallback1;
            SetMainCallback2(gMain.savedCallback);
        }
    }
}

static void Intro_DelayAndEnd(u32 battler)
{
    if (--gBattleSpritesDataPtr->healthBoxesData[battler].introEndDelay == (u8)-1)
    {
        gBattleSpritesDataPtr->healthBoxesData[battler].introEndDelay = 0;
        PlayerBufferExecCompleted(battler);
    }
}

static void Intro_WaitForShinyAnimAndHealthbox(u32 battler)
{
    bool8 healthboxAnimDone = FALSE;

    // Check if healthbox has finished sliding in
    if (TwoPlayerIntroMons(battler) && !(gBattleTypeFlags & BATTLE_TYPE_MULTI))
    {
        if (gSprites[gHealthboxSpriteIds[battler]].callback == SpriteCallbackDummy
         && gSprites[gHealthboxSpriteIds[BATTLE_PARTNER(battler)]].callback == SpriteCallbackDummy)
            healthboxAnimDone = TRUE;
    }
    else
    {
        if (gSprites[gHealthboxSpriteIds[battler]].callback == SpriteCallbackDummy)
            healthboxAnimDone = TRUE;
    }

    // If healthbox and shiny anim are done
    if (healthboxAnimDone && gBattleSpritesDataPtr->healthBoxesData[battler].finishedShinyMonAnim
        && gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].finishedShinyMonAnim)
    {
        // Reset shiny anim (even if it didn't occur)
        gBattleSpritesDataPtr->healthBoxesData[battler].triedShinyMonAnim = FALSE;
        gBattleSpritesDataPtr->healthBoxesData[battler].finishedShinyMonAnim = FALSE;
        gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].triedShinyMonAnim = FALSE;
        gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].finishedShinyMonAnim = FALSE;
        FreeSpriteTilesByTag(ANIM_TAG_GOLD_STARS);
        FreeSpritePaletteByTag(ANIM_TAG_GOLD_STARS);

        HandleLowHpMusicChange(&gPlayerParty[gBattlerPartyIndexes[battler]], battler);

        if (TwoPlayerIntroMons(battler))
            HandleLowHpMusicChange(&gPlayerParty[gBattlerPartyIndexes[BATTLE_PARTNER(battler)]], BATTLE_PARTNER(battler));

        gBattleSpritesDataPtr->healthBoxesData[battler].introEndDelay = 3;
        gBattlerControllerFuncs[battler] = Intro_DelayAndEnd;
    }
}

static void Intro_TryShinyAnimShowHealthbox(u32 battler)
{
    bool32 bgmRestored = FALSE;
    bool32 battlerAnimsDone = FALSE;

    // Start shiny animation if applicable for 1st pokemon
    if (!gBattleSpritesDataPtr->healthBoxesData[battler].triedShinyMonAnim
     && !gBattleSpritesDataPtr->healthBoxesData[battler].ballAnimActive)
        TryShinyAnimation(battler, &gPlayerParty[gBattlerPartyIndexes[battler]]);

    // Start shiny animation if applicable for 2nd pokemon
    if (!gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].triedShinyMonAnim
     && !gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].ballAnimActive)
        TryShinyAnimation(BATTLE_PARTNER(battler), &gPlayerParty[gBattlerPartyIndexes[BATTLE_PARTNER(battler)]]);

    // Show healthbox after ball anim
    if (!gBattleSpritesDataPtr->healthBoxesData[battler].ballAnimActive
     && !gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].ballAnimActive)
    {
        if (!gBattleSpritesDataPtr->healthBoxesData[battler].healthboxSlideInStarted)
        {
            if (TwoPlayerIntroMons(battler) && !(gBattleTypeFlags & BATTLE_TYPE_MULTI))
            {
                UpdateHealthboxAttribute(gHealthboxSpriteIds[BATTLE_PARTNER(battler)], &gPlayerParty[gBattlerPartyIndexes[BATTLE_PARTNER(battler)]], HEALTHBOX_ALL);
                StartHealthboxSlideIn(BATTLE_PARTNER(battler));
                SetHealthboxSpriteVisible(gHealthboxSpriteIds[BATTLE_PARTNER(battler)]);
            }
            UpdateHealthboxAttribute(gHealthboxSpriteIds[battler], &gPlayerParty[gBattlerPartyIndexes[battler]], HEALTHBOX_ALL);
            StartHealthboxSlideIn(battler);
            SetHealthboxSpriteVisible(gHealthboxSpriteIds[battler]);
        }
        gBattleSpritesDataPtr->healthBoxesData[battler].healthboxSlideInStarted = TRUE;
    }

    // Restore bgm after cry has played and healthbox anim is started
    if (!gBattleSpritesDataPtr->healthBoxesData[battler].waitForCry
        && gBattleSpritesDataPtr->healthBoxesData[battler].healthboxSlideInStarted
        && !gBattleSpritesDataPtr->healthBoxesData[BATTLE_PARTNER(battler)].waitForCry
        && !IsCryPlayingOrClearCrySongs())
    {
        if (!gBattleSpritesDataPtr->healthBoxesData[battler].bgmRestored)
        {
            if (gBattleTypeFlags & BATTLE_TYPE_MULTI && gBattleTypeFlags & BATTLE_TYPE_LINK)
                m4aMPlayContinue(&gMPlayInfo_BGM);
            else
                m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 0x100);
        }
        gBattleSpritesDataPtr->healthBoxesData[battler].bgmRestored = TRUE;
        bgmRestored = TRUE;
    }

    // Wait for battler anims
    if (TwoPlayerIntroMons(battler) && !(gBattleTypeFlags & BATTLE_TYPE_MULTI))
    {
        if (gSprites[gBattleControllerData[battler]].callback == SpriteCallbackDummy
            && gSprites[gBattlerSpriteIds[battler]].callback == SpriteCallbackDummy
            && gSprites[gBattleControllerData[BATTLE_PARTNER(battler)]].callback == SpriteCallbackDummy
            && gSprites[gBattlerSpriteIds[BATTLE_PARTNER(battler)]].callback == SpriteCallbackDummy)
        {
            battlerAnimsDone = TRUE;
        }
    }
    else
    {
        if (gSprites[gBattleControllerData[battler]].callback == SpriteCallbackDummy
            && gSprites[gBattlerSpriteIds[battler]].callback == SpriteCallbackDummy)
        {
            battlerAnimsDone = TRUE;
        }
    }

    // Clean up
    if (bgmRestored && battlerAnimsDone)
    {
        if (TwoPlayerIntroMons(battler) && !(gBattleTypeFlags & BATTLE_TYPE_MULTI))
            DestroySprite(&gSprites[gBattleControllerData[BATTLE_PARTNER(battler)]]);
        DestroySprite(&gSprites[gBattleControllerData[battler]]);

        gBattleSpritesDataPtr->animationData->introAnimActive = FALSE;
        gBattleSpritesDataPtr->healthBoxesData[battler].bgmRestored = FALSE;
        gBattleSpritesDataPtr->healthBoxesData[battler].healthboxSlideInStarted = FALSE;

        gBattlerControllerFuncs[battler] = Intro_WaitForShinyAnimAndHealthbox;
    }
}

static void SwitchIn_CleanShinyAnimShowSubstitute(u32 battler)
{
    if (gSprites[gHealthboxSpriteIds[battler]].callback == SpriteCallbackDummy
     && gBattleSpritesDataPtr->healthBoxesData[battler].finishedShinyMonAnim
     && gSprites[gBattlerSpriteIds[battler]].callback == SpriteCallbackDummy)
    {
        CopyBattleSpriteInvisibility(battler);

        // Reset shiny anim (even if it didn't occur)
        gBattleSpritesDataPtr->healthBoxesData[battler].triedShinyMonAnim = FALSE;
        gBattleSpritesDataPtr->healthBoxesData[battler].finishedShinyMonAnim = FALSE;
        FreeSpriteTilesByTag(ANIM_TAG_GOLD_STARS);
        FreeSpritePaletteByTag(ANIM_TAG_GOLD_STARS);

        // Check if Substitute should be shown
        if (gBattleSpritesDataPtr->battlerData[battler].behindSubstitute)
            InitAndLaunchSpecialAnimation(battler, battler, battler, B_ANIM_MON_TO_SUBSTITUTE);

        gBattlerControllerFuncs[battler] = SwitchIn_HandleSoundAndEnd;
    }
}

static void SwitchIn_HandleSoundAndEnd(u32 battler)
{
    if (!gBattleSpritesDataPtr->healthBoxesData[battler].specialAnimActive
        && !IsCryPlayingOrClearCrySongs())
    {
        m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 0x100);
        HandleLowHpMusicChange(&gPlayerParty[gBattlerPartyIndexes[battler]], battler);
        PlayerBufferExecCompleted(battler);
    }
}

static void SwitchIn_TryShinyAnimShowHealthbox(u32 battler)
{
    // Start shiny animation if applicable
    if (!gBattleSpritesDataPtr->healthBoxesData[battler].triedShinyMonAnim
        && !gBattleSpritesDataPtr->healthBoxesData[battler].ballAnimActive)
        TryShinyAnimation(battler, &gPlayerParty[gBattlerPartyIndexes[battler]]);

    // Wait for ball anim, then show healthbox
    if (gSprites[gBattleControllerData[battler]].callback == SpriteCallbackDummy
     && !gBattleSpritesDataPtr->healthBoxesData[battler].ballAnimActive)
    {
        DestroySprite(&gSprites[gBattleControllerData[battler]]);
        UpdateHealthboxAttribute(gHealthboxSpriteIds[battler], &gPlayerParty[gBattlerPartyIndexes[battler]], HEALTHBOX_ALL);
        StartHealthboxSlideIn(battler);
        SetHealthboxSpriteVisible(gHealthboxSpriteIds[battler]);
        gBattlerControllerFuncs[battler] = SwitchIn_CleanShinyAnimShowSubstitute;
    }
}

void Task_PlayerController_RestoreBgmAfterCry(u8 taskId)
{
    if (!IsCryPlayingOrClearCrySongs())
    {
        m4aMPlayVolumeControl(&gMPlayInfo_BGM, TRACKS_ALL, 0x100);
        DestroyTask(taskId);
    }
}

#define tExpTask_monId          data[0]
#define tExpTask_battler        data[2]
#define tExpTask_gainedExp_1    data[3]
#define tExpTask_gainedExp_2    data[4] // Stored as two half-words containing a word.
#define tExpTask_frames         data[10]

static s32 GetTaskExpValue(u8 taskId)
{
    return (u16)(gTasks[taskId].tExpTask_gainedExp_1) | (gTasks[taskId].tExpTask_gainedExp_2 << 16);
}

static void Task_GiveExpToMon(u8 taskId)
{
    u32 monId = (u8)(gTasks[taskId].tExpTask_monId);
    u8 battler = gTasks[taskId].tExpTask_battler;
    s32 gainedExp = GetTaskExpValue(taskId);

    if (WhichBattleCoords(battler) == 1 || monId != gBattlerPartyIndexes[battler]) // Give exp without moving the expbar.
    {
        struct Pokemon *mon = &gPlayerParty[monId];
        u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);  /* MON_DATA_ACCESS */
        u8 level = GetMonData(mon, MON_DATA_LEVEL, NULL);
        u32 currExp = GetMonData(mon, MON_DATA_EXP, NULL);
        u32 nextLvlExp = Rogue_ModifyExperienceTables(gSpeciesInfo[species].growthRate, level + 1);

        if (currExp + gainedExp >= nextLvlExp)
        {
            SetMonData(mon, MON_DATA_EXP, &nextLvlExp);
            RecalculateMonStatsInBattle(battler, mon);

            gainedExp -= nextLvlExp - currExp;
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, RET_VALUE_LEVELED_UP, gainedExp);

            if (IsDoubleBattle() == TRUE
             && (monId == gBattlerPartyIndexes[battler] || monId == gBattlerPartyIndexes[BATTLE_PARTNER(battler)]))
                gTasks[taskId].func = Task_LaunchLvlUpAnim;
            else
                gTasks[taskId].func = Task_SetControllerToWaitForString;
        }
        else
        {
            currExp += gainedExp;
            SetMonData(mon, MON_DATA_EXP, &currExp);
            gBattlerControllerFuncs[battler] = Controller_WaitForString;
            DestroyTask(taskId);
        }
    }
    else
    {
        gTasks[taskId].func = Task_PrepareToGiveExpWithExpBar;
    }
}

static void Task_PrepareToGiveExpWithExpBar(u8 taskId)
{
    u8 monIndex = gTasks[taskId].tExpTask_monId;
    s32 gainedExp = GetTaskExpValue(taskId);
    u8 battler = gTasks[taskId].tExpTask_battler;
    struct Pokemon *mon = &gPlayerParty[monIndex];
    u8 level = GetMonData(mon, MON_DATA_LEVEL, NULL);  /* MON_DATA_ACCESS */
    u16 species = GetMonData(mon, MON_DATA_SPECIES, NULL);
    u32 exp = GetMonData(mon, MON_DATA_EXP, NULL);
    u32 currLvlExp = Rogue_ModifyExperienceTables(gSpeciesInfo[species].growthRate, level);
    u32 expToNextLvl;

    exp -= currLvlExp;
    expToNextLvl = Rogue_ModifyExperienceTables(gSpeciesInfo[species].growthRate, level + 1) - currLvlExp;
    SetBattleBarStruct(battler, gHealthboxSpriteIds[battler], expToNextLvl, exp, -gainedExp);
    TestRunner_Battle_RecordExp(battler, exp, -gainedExp);
    if(!Rogue_UseFastLevelUpAnim())
        PlaySE(SE_EXP);

    gTasks[taskId].func = Task_GiveExpWithExpBar;
}

static void Task_GiveExpWithExpBar(u8 taskId)
{
    u8 level;
    u16 species;
    s32 currExp, expOnNextLvl, newExpPoints;

    if (gTasks[taskId].tExpTask_frames < (Rogue_UseFastLevelUpAnim() ? 0 : 3))
    {
        gTasks[taskId].tExpTask_frames++;
    }
    else
    {
        u8 monId = gTasks[taskId].tExpTask_monId;
        s32 gainedExp = GetTaskExpValue(taskId);
        u8 battler = gTasks[taskId].tExpTask_battler;

        newExpPoints = MoveBattleBar(battler, gHealthboxSpriteIds[battler], EXP_BAR, 0);
        SetHealthboxSpriteVisible(gHealthboxSpriteIds[battler]);
        if (newExpPoints == -1) // The bar has been filled with given exp points.
        {
            m4aSongNumStop(SE_EXP);
            level = GetMonData(&gPlayerParty[monId], MON_DATA_LEVEL, NULL);  /* MON_DATA_ACCESS */
            currExp = GetMonData(&gPlayerParty[monId], MON_DATA_EXP, NULL);
            species = GetMonData(&gPlayerParty[monId], MON_DATA_SPECIES, NULL);
            expOnNextLvl = Rogue_ModifyExperienceTables(gSpeciesInfo[species].growthRate, level + 1);

            if (currExp + gainedExp >= expOnNextLvl)
            {
                SetMonData(&gPlayerParty[monId], MON_DATA_EXP, &expOnNextLvl);
                RecalculateMonStatsInBattle(battler, &gPlayerParty[monId]);

                gainedExp -= expOnNextLvl - currExp;
                BtlController_EmitTwoReturnValues(battler, BUFFER_B, RET_VALUE_LEVELED_UP, gainedExp);
                gTasks[taskId].func = Task_LaunchLvlUpAnim;
            }
            else
            {
                currExp += gainedExp;
                SetMonData(&gPlayerParty[monId], MON_DATA_EXP, &currExp);
                gBattlerControllerFuncs[battler] = Controller_WaitForString;
                DestroyTask(taskId);
            }
        }
    }
}

static void Task_LaunchLvlUpAnim(u8 taskId)
{
    u8 battler = gTasks[taskId].tExpTask_battler;
    u8 monIndex = gTasks[taskId].tExpTask_monId;

    if (IsDoubleBattle() == TRUE && monIndex == gBattlerPartyIndexes[BATTLE_PARTNER(battler)])
        battler ^= BIT_FLANK;

    InitAndLaunchSpecialAnimation(battler, battler, battler, B_ANIM_LVL_UP);
    gTasks[taskId].func = Task_UpdateLvlInHealthbox;
}

static void Task_UpdateLvlInHealthbox(u8 taskId)
{
    u8 battler = gTasks[taskId].tExpTask_battler;

    if (!gBattleSpritesDataPtr->healthBoxesData[battler].specialAnimActive)
    {
        u8 monIndex = gTasks[taskId].tExpTask_monId;

        if (IsDoubleBattle() == TRUE && monIndex == gBattlerPartyIndexes[BATTLE_PARTNER(battler)])
            UpdateHealthboxAttribute(gHealthboxSpriteIds[BATTLE_PARTNER(battler)], &gPlayerParty[monIndex], HEALTHBOX_ALL);
        else
            UpdateHealthboxAttribute(gHealthboxSpriteIds[battler], &gPlayerParty[monIndex], HEALTHBOX_ALL);

        gTasks[taskId].func = Task_SetControllerToWaitForString;
    }
}

static void Task_SetControllerToWaitForString(u8 taskId)
{
    u8 battler = gTasks[taskId].tExpTask_battler;
    gBattlerControllerFuncs[battler] = Controller_WaitForString;
    DestroyTask(taskId);
}

static void OpenPartyMenuToChooseMon(u32 battler)
{
    if (!gPaletteFade.active)
    {
        u8 caseId;

        gBattlerControllerFuncs[battler] = WaitForMonSelection;
        caseId = gTasks[gBattleControllerData[battler]].data[0];
        DestroyTask(gBattleControllerData[battler]);
        FreeAllWindowBuffers();
        OpenPartyMenuInBattle(caseId);
    }
}

static void WaitForMonSelection(u32 battler)
{
    if (gMain.callback2 == BattleMainCB2 && !gPaletteFade.active)
    {
        if (gPartyMenuUseExitCallback == TRUE)
            BtlController_EmitChosenMonReturnValue(battler, BUFFER_B, gSelectedMonPartyId, gBattlePartyCurrentOrder);
        else
            BtlController_EmitChosenMonReturnValue(battler, BUFFER_B, PARTY_SIZE, NULL);

        if ((gBattleResources->bufferA[battler][1] & 0xF) == 1)
            PrintLinkStandbyMsg();

        PlayerBufferExecCompleted(battler);
    }
}

static void OpenBagAndChooseItem(u32 battler)
{
    if (!gPaletteFade.active)
    {
        gBattlerControllerFuncs[battler] = CompleteWhenChoseItem;
        ReshowBattleScreenDummy();
        FreeAllWindowBuffers();
        CB2_BagMenuFromBattle();
    }
}

static void CompleteWhenChoseItem(u32 battler)
{
    if (gMain.callback2 == BattleMainCB2 && !gPaletteFade.active)
    {
        BtlController_EmitOneReturnValue(battler, BUFFER_B, gSpecialVar_ItemId);
        PlayerBufferExecCompleted(battler);
    }
}

static void PlayerHandleYesNoInput(u32 battler)
{
    if (JOY_NEW(DPAD_UP) && gMultiUsePlayerCursor != 0)
    {
        PlaySE(SE_SELECT);
        BattleDestroyYesNoCursorAt(gMultiUsePlayerCursor);
        gMultiUsePlayerCursor = 0;
        BattleCreateYesNoCursorAt(0);
    }
    if (JOY_NEW(DPAD_DOWN) && gMultiUsePlayerCursor == 0)
    {
        PlaySE(SE_SELECT);
        BattleDestroyYesNoCursorAt(gMultiUsePlayerCursor);
        gMultiUsePlayerCursor = 1;
        BattleCreateYesNoCursorAt(1);
    }
    if (JOY_NEW(A_BUTTON))
    {
        HandleBattleWindow(YESNOBOX_X_Y, WINDOW_CLEAR);
        PlaySE(SE_SELECT);

        if (gMultiUsePlayerCursor != 0)
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, 0xE, 0);
        else
            BtlController_EmitTwoReturnValues(battler, BUFFER_B, 0xD, 0);

        PlayerBufferExecCompleted(battler);
    }
    if (JOY_NEW(B_BUTTON))
    {
        HandleBattleWindow(YESNOBOX_X_Y, WINDOW_CLEAR);
        PlaySE(SE_SELECT);
        PlayerBufferExecCompleted(battler);
    }
}

static void MoveSelectionDisplayMoveNames(u32 battler)
{
    s32 i;
    struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
    bool32 showMax = IsDynamaxed(battler) || (gBattleStruct->dynamax.playerSelect && CanDynamax(battler));
    gNumberOfMovesToChoose = 0;

    for (i = 0; i < MAX_MON_MOVES; i++)
    {
        MoveSelectionDestroyCursorAt(i);
        if (showMax)
            StringCopy(gDisplayedStringBattle, gMoveNames[GetMaxMoveForSelection(battler, moveInfo->moves[i])]);
        else
            StringCopy(gDisplayedStringBattle, gMoveNames[moveInfo->moves[i]]);
        // Prints on windows B_WIN_MOVE_NAME_1, B_WIN_MOVE_NAME_2, B_WIN_MOVE_NAME_3, B_WIN_MOVE_NAME_4
        BattlePutTextOnWindow(gDisplayedStringBattle, i + B_WIN_MOVE_NAME_1);
        if (moveInfo->moves[i] != MOVE_NONE)
            gNumberOfMovesToChoose++;
    }
}

static void MoveSelectionDisplayPpString(u32 battler)
{
    StringCopy(gDisplayedStringBattle, gText_MoveInterfacePP);
    BattlePutTextOnWindow(gDisplayedStringBattle, B_WIN_PP);
}

static void FormatMovePp(u8 *dst, const struct ChooseMoveStruct *info, u32 slot)
{
    dst = ConvertIntToDecimalStringN(dst, info->currentPp[slot], STR_CONV_MODE_RIGHT_ALIGN, 2);
    *dst++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(dst, info->maxPp[slot], STR_CONV_MODE_RIGHT_ALIGN, 2);
}

static void MoveSelectionDisplayPpNumber(u32 battler)
{
    const struct ChooseMoveStruct *info = (const struct ChooseMoveStruct *)&gBattleResources->bufferA[battler][4];
    if (gBattleResources->bufferA[battler][2] == TRUE)
        return;

    SetPpNumbersPaletteInMoveSelection(battler);
    FormatMovePp(gDisplayedStringBattle, info, gMoveSelectionCursor[battler]);
    BattlePutTextOnWindow(gDisplayedStringBattle, B_WIN_PP_REMAINING);
}

u8 GetMoveDisplayTyping(u32 battler, u16 move)
{
    u8 moveType = gBattleMoves[move].type;

    // Already resolved. Never borrow a previous attack's dynamic type.
    if (IsZMove(move) || IsMaxMove(move))
        return moveType;

    if(move == MOVE_HIDDEN_POWER)
        return CalcMonHiddenPowerType(&gPlayerParty[gBattlerPartyIndexes[battler]]);

#ifdef ROGUE_EXPANSION
    else if (move == MOVE_IVY_CUDGEL)
    {
        struct Pokemon* mon = &GetSideParty(GetBattlerSide(battler))[gBattlerPartyIndexes[battler]];
        u32 itemId = GetMonData(mon, MON_DATA_HELD_ITEM, NULL);  /* MON_DATA_ACCESS */

        if (ItemId_GetHoldEffect(itemId) == HOLD_EFFECT_MASK)
            moveType = ItemId_GetSecondaryId(itemId);
        else
            moveType = gBattleMoves[MOVE_IVY_CUDGEL].type;
        return moveType;
    }
    else if (move == MOVE_REVELATION_DANCE)
    {
        // Kleen | Match ResolveDynamicMoveType while the Tera preview is
        // still reversible. Stellar keeps the first available battle type.
        if ((gBattleStruct->tera.playerSelect || IsTerastallized(battler)) && GetBattlerTeraType(battler) != TYPE_STELLAR)
            moveType = GetBattlerTeraType(battler);
        else if (gBattleMons[battler].type1 != TYPE_MYSTERY)
            moveType = gBattleMons[battler].type1;
        else if (gBattleMons[battler].type2 != TYPE_MYSTERY)
            moveType = gBattleMons[battler].type2;
        else if (gBattleMons[battler].type3 != TYPE_MYSTERY)
            moveType = gBattleMons[battler].type3;
    }
    else if (move == MOVE_TERA_BLAST)
    {
        if (gBattleStruct->tera.playerSelect || IsTerastallized(battler))
            moveType = GetBattlerTeraType(battler);
    }
    else if (move == MOVE_TERA_STARSTORM)
    {
        if (gBattleMons[battler].species == SPECIES_TERAPAGOS_STELLAR
        || (gBattleStruct->tera.playerSelect && gBattleMons[battler].species == SPECIES_TERAPAGOS_TERASTAL))
            moveType = TYPE_STELLAR;
    }

    // Preview active conversions without changing the next attack or consuming a gem.
    if (gBattleStruct->mega.playerSelect)
    {
        u32 converted = GetMegaMoveTypeForSelection(battler, move);
        if (converted != TYPE_NONE)
            return converted;
    }
    else
    {
        bool32 locked = (move == MOVE_TERA_BLAST && (gBattleStruct->tera.playerSelect || IsTerastallized(battler)))
                     || (move == MOVE_TERA_STARSTORM && moveType == TYPE_STELLAR);
        FOR_EACH_TRAIT(battler, GetBattlerAbility(battler))
        {
            u32 converted = GetTraitMoveType(move, traitId, locked);  /* MOVE_POWER_PREVIEW */
            if (converted != TYPE_NONE)
                return converted;
        }
    }
#endif
    return moveType;
}

#define TYPE_x0     0
#define TYPE_x0_25  5
#define TYPE_x0_50  10
#define TYPE_x1     20
#define TYPE_x2     40
#define TYPE_x4     80

int GetMovePower(u16 move, u8 moveType, u16 defType1, u16 defType2, u16 defAbility, u16 mode);

extern const u8 gText_MoveEffective[];
extern const u8 gText_MoveNoEffect[];
extern const u8 gText_MoveSuperEffective[];
extern const u8 gText_MoveNotVeryEffective[];
extern const u8 gText_MoveSlash[];
extern const u8 gText_MoveShortEffective[];
extern const u8 gText_MoveShortNoEffect[];
extern const u8 gText_MoveShortSuperEffective[];
extern const u8 gText_MoveShortNotVeryEffective[];

enum
{
    EFFECTIVENESS_NO_EFFECT,
    EFFECTIVENESS_NOT_VERY_EFFECTIVE,
    EFFECTIVENESS_EFFECTIVE,
    EFFECTIVENESS_SUPER_EFFECTIVE,
};

static u16 GetDisplayAbility(u16 ability)
{
    if(ability != ABILITY_WONDER_GUARD)
    {
        // Don't spoil the vast majority of abilities
        ability = ABILITY_NONE;
    }

    return ability;
}

static u8 GetDisplayEffectiveness(u16 move, u16 displayType, u32 battler, u32 opposingBattler, u16 ability)
{
#ifdef ROGUE_EXPANSION
    uq4_12_t typeModifier = CalcTypeEffectivenessMultiplierForUI(move, displayType, battler, opposingBattler, GetDisplayAbility(ability), FALSE);

    if (typeModifier == UQ_4_12(0.0))
    {
        return EFFECTIVENESS_NO_EFFECT;
    }
    else if (typeModifier < UQ_4_12(1.0))
    {
        return EFFECTIVENESS_NOT_VERY_EFFECTIVE;
    }
    else if (typeModifier == UQ_4_12(1.0))
    {
        return EFFECTIVENESS_EFFECTIVE;
    }
    else // if (typeModifier > UQ_4_12(1.0))
    {
        return EFFECTIVENESS_SUPER_EFFECTIVE;
    }
#else
    u8 type1 = gBattleMons[opposingBattler].type1;
    u8 type2 = gBattleMons[opposingBattler].type2;
    int typeEffect = GetMovePower(move, displayType, type1, type2, GetDisplayAbility(ability), 0);

    if(typeEffect == TYPE_x0)
    {
        return EFFECTIVENESS_NO_EFFECT;
    }
    else if(typeEffect == TYPE_x1)
    {
        return EFFECTIVENESS_EFFECTIVE;
    }
    else if(typeEffect < TYPE_x1)
    {
        return EFFECTIVENESS_NOT_VERY_EFFECTIVE;
    }
    else //if(typeEffect > TYPE_x1)
    {
        return EFFECTIVENESS_SUPER_EFFECTIVE;
    }
#endif
}

static u8 const* GetDisplayEffectivenessLongString(u8 effectiveness)
{
    switch (effectiveness)
    {
    case EFFECTIVENESS_NO_EFFECT:
        return gText_MoveNoEffect;

    case EFFECTIVENESS_NOT_VERY_EFFECTIVE:
        return gText_MoveNotVeryEffective;

    case EFFECTIVENESS_SUPER_EFFECTIVE:
        return gText_MoveSuperEffective;

    //case EFFECTIVENESS_EFFECTIVE:
    default:
        return gText_MoveEffective;
    }
}

static u8 const* GetDisplayEffectivenessShortString(u8 effectiveness)
{
    switch (effectiveness)
    {
    case EFFECTIVENESS_NO_EFFECT:
        return gText_MoveShortNoEffect;

    case EFFECTIVENESS_NOT_VERY_EFFECTIVE:
        return gText_MoveShortNotVeryEffective;

    case EFFECTIVENESS_SUPER_EFFECTIVE:
        return gText_MoveShortSuperEffective;

    //case EFFECTIVENESS_EFFECTIVE:
    default:
        return gText_MoveShortEffective;
    }
}

static void MoveSelectionDisplayMoveType(u32 battler)
{
    struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
    u16 move = moveInfo->moves[gMoveSelectionCursor[battler]];

    if ((gBattleStruct->dynamax.playerSelect && CanDynamax(battler)) || IsDynamaxed(battler))
        move = GetMaxMoveForSelection(battler, move);
    DisplayMoveTypeAndEffectiveness(battler, move);
}

// Kleen | Reuse the 64x32 move-switch window over the same right panel.
// Three compact rows keep PP and both matchups visible. Two attacks can
// share a Max name while their base moves give them different powers.
static void DrawMaxMoveDetails(u32 battler, u16 maxMove, u8 type, const u8 *effectiveness)
{
    static const u8 normal[] = {TEXT_COLOR_TRANSPARENT, 13, 15};
    static const u8 ppColors[] = {TEXT_COLOR_TRANSPARENT, 12, 11};
    static const u8 powerLabel[] = _("Power");
    static const u8 dash[] = _("-");
    const struct ChooseMoveStruct *info = (const struct ChooseMoveStruct *)&gBattleResources->bufferA[battler][4];
    u32 slot = gMoveSelectionCursor[battler];
    u8 text[8];
    u8 win = B_WIN_SWITCH_PROMPT;

    FillWindowPixelBuffer(win, PIXEL_FILL(14));
    AddTextPrinterParameterized3(win, FONT_SMALL_NARROW, 0, 0, normal, TEXT_SKIP_DRAW, gTypeNames[type]);
    if (gBattleResources->bufferA[battler][2] != TRUE)
    {
        FormatMovePp(text, info, slot);
        AddTextPrinterParameterized3(win, FONT_SMALL_NARROW, 36, 0, ppColors, TEXT_SKIP_DRAW, text);
    }
    AddTextPrinterParameterized3(win, FONT_SMALL_NARROW, 0, 10, normal, TEXT_SKIP_DRAW, powerLabel);
    if (maxMove == MOVE_MAX_GUARD)
        StringCopy(text, dash);
    else
        ConvertIntToDecimalStringN(text, GetMaxMovePower(info->moves[slot], maxMove), STR_CONV_MODE_LEFT_ALIGN, 3);
    AddTextPrinterParameterized3(win, FONT_SMALL_NARROW, 61 - GetStringWidth(FONT_SMALL_NARROW, text, 0), 10, normal, TEXT_SKIP_DRAW, text);
    AddTextPrinterParameterized3(win, FONT_SMALL_NARROW, 0, 20, normal, TEXT_SKIP_DRAW, effectiveness);
    PutWindowTilemap(win);
    CopyWindowToVram(win, COPYWIN_FULL);
}

void DisplayMoveTypeAndEffectiveness(u32 battler, u16 move)
{
    u8 *txtPtr;
    u8 displayType = GetMoveDisplayTyping(battler, move);

    if (!IsMaxMove(move))
        BattlePutTextOnWindow(gTypeNames[displayType], B_WIN_PP);
    txtPtr = gDisplayedStringBattle;

    if (move == MOVE_NONE || move == MOVE_UNAVAILABLE || gBattleMoves[move].power == 0)
    {
        // -
        *(txtPtr)++ = CHAR_HYPHEN;
        *(txtPtr)++ = EOS;
    }
    else if(IsDoubleBattle())
    {
        u8 opposingBattlerLeft = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);
        u8 opposingBattlerRight = GetBattlerAtPosition(B_POSITION_OPPONENT_RIGHT);
        u16 opposingSpeciesLeft = gBattleMons[opposingBattlerLeft].hp == 0 ? SPECIES_NONE : gBattleMons[opposingBattlerLeft].species;
        u16 opposingSpeciesRight = gBattleMons[opposingBattlerRight].hp == 0 ? SPECIES_NONE : gBattleMons[opposingBattlerRight].species;
        u8 effectivenessLeft = GetDisplayEffectiveness(move, displayType, battler, opposingBattlerLeft, gBattleMons[opposingBattlerLeft].ability);
        u8 effectivenessRight = GetDisplayEffectiveness(move, displayType, battler, opposingBattlerRight, gBattleMons[opposingBattlerRight].ability);
        
        // Only has mon in right slot
        if(opposingSpeciesLeft == SPECIES_NONE)
        {
            txtPtr = StringCopy(txtPtr, GetDisplayEffectivenessLongString(effectivenessRight));
        }
        // Only has mon in left slot
        else if(opposingSpeciesRight == SPECIES_NONE)
        {
            txtPtr = StringCopy(txtPtr, GetDisplayEffectivenessLongString(effectivenessLeft));
        }
        // Mons are alive in both slots
        else
        {
            txtPtr = StringCopy(txtPtr, GetDisplayEffectivenessShortString(effectivenessRight));
            txtPtr = StringCopy(txtPtr, gText_MoveSlash);
            txtPtr = StringCopy(txtPtr, GetDisplayEffectivenessShortString(effectivenessLeft));
        }
    }
    else
    {
        u8 opposingPosition = BATTLE_OPPOSITE(GetBattlerPosition(battler));
        u8 opposingBattler = GetBattlerAtPosition(opposingPosition);
        u8 effectiveness = GetDisplayEffectiveness(move, displayType, battler, opposingBattler, gBattleMons[opposingBattler].ability);
        
        txtPtr = StringCopy(txtPtr, GetDisplayEffectivenessLongString(effectiveness));
    }

    *txtPtr = EOS;
    if (IsMaxMove(move))
        DrawMaxMoveDetails(battler, move, displayType, gDisplayedStringBattle);
    else
        BattlePutTextOnWindow(gDisplayedStringBattle, B_WIN_MOVE_TYPE);
}

#define FLIP_VERTICAL (0x08 << 8)
#define FLIP_HORIZONTAL (0x04 << 8)

void MoveSelectionCreateCursorAt(u8 cursorPosition, u8 baseTileNum)
{
    u16 src[2];
    src[0] = (0x3);
    src[1] = (0x3) | FLIP_VERTICAL;

    CopyToBgTilemapBufferRect_ChangePalette(0, src, 9 * (cursorPosition & 1) + 1, 55 + (cursorPosition & 2), 1, 2, 0x11);
    CopyBgTilemapBufferToVram(0);
}

void MoveSelectionDestroyCursorAt(u8 cursorPosition)
{
    u16 src[2];
    src[0] = 0xA;
    src[1] = 0xA;

    CopyToBgTilemapBufferRect_ChangePalette(0, src, 9 * (cursorPosition & 1) + 1, 55 + (cursorPosition & 2), 1, 2, 0x11);
    CopyBgTilemapBufferToVram(0);
}

void ActionSelectionCreateCursorAt(u8 cursorPosition, u8 baseTileNum)
{
    u16 src[2];
    src[0] = (0x3);
    src[1] = (0x3) | FLIP_VERTICAL;

    CopyToBgTilemapBufferRect_ChangePalette(0, src, 7 * (cursorPosition & 1) + 16, 35 + (cursorPosition & 2), 1, 2, 0x11);
    CopyBgTilemapBufferToVram(0);
}

void ActionSelectionDestroyCursorAt(u8 cursorPosition)
{
    u16 src[2];
    src[0] = 0xA;
    src[1] = 0xA;

    CopyToBgTilemapBufferRect_ChangePalette(0, src, 7 * (cursorPosition & 1) + 16, 35 + (cursorPosition & 2), 1, 2, 0x11);
    CopyBgTilemapBufferToVram(0);
}

#undef FLIP_VERTICAL
#undef FLIP_HORIZONTAL

void CB2_SetUpReshowBattleScreenAfterMenu(void)
{
    SetMainCallback2(ReshowBattleScreenAfterMenu);
}

void CB2_SetUpReshowBattleScreenAfterMenu2(void)
{
    SetMainCallback2(ReshowBattleScreenAfterMenu);
}

static void PrintLinkStandbyMsg(void)
{
    if (gBattleTypeFlags & BATTLE_TYPE_LINK)
    {
        gBattle_BG0_X = 0;
        gBattle_BG0_Y = 0;
        BattlePutTextOnWindow(gText_LinkStandby, B_WIN_MSG);
    }
}

static void PlayerHandleLoadMonSprite(u32 battler)
{
    BattleLoadMonSpriteGfx(&gPlayerParty[gBattlerPartyIndexes[battler]], battler);
    gSprites[gBattlerSpriteIds[battler]].oam.paletteNum = battler;
    gBattlerControllerFuncs[battler] = CompleteOnBattlerSpritePosX_0;
}

static void PlayerHandleSwitchInAnim(u32 battler)
{
    // Kleen | Dynamax and Gigantamax replay the ball animation for the
    // same Pokémon. PrepareBattlerForDynamax already marked this slot,
    // whereas a real switch clears Dynamax before the new send-out.
    // Keep the slot itself, since several moves can share one Max name.
    // The animation's substitute flag is also used by real switches.
    if (!IsDynamaxed(battler))
    {
        gActionSelectionCursor[battler] = 0;
        gMoveSelectionCursor[battler] = 0;
    }
    BtlController_HandleSwitchInAnim(battler, TRUE, SwitchIn_TryShinyAnimShowHealthbox);
}

u32 LinkPlayerGetTrainerPicId(u32 multiplayerId)
{
    u32 trainerPicId;

    u8 gender = gLinkPlayers[multiplayerId].gender;
    u8 version = gLinkPlayers[multiplayerId].version & 0xFF;

    if (version == VERSION_FIRE_RED || version == VERSION_LEAF_GREEN)
        trainerPicId = gender + TRAINER_BACK_PIC_RED;
    else if (version == VERSION_RUBY || version == VERSION_SAPPHIRE)
        trainerPicId = gender + TRAINER_BACK_PIC_RUBY_SAPPHIRE_BRENDAN;
    else
        trainerPicId = RoguePlayer_GetTrainerBackPic();

    return trainerPicId;

}

static u32 PlayerGetTrainerBackPicId(void)
{
    u32 trainerPicId;

    if (gBattleTypeFlags & BATTLE_TYPE_LINK)
        trainerPicId = LinkPlayerGetTrainerPicId(GetMultiplayerId());
    else
        trainerPicId = RoguePlayer_GetTrainerBackPic();

    return trainerPicId;
}

// In emerald it's possible to have a tag battle in the battle frontier facilities with AI
// which use the front sprite for both the player and the partner as opposed to any other battles (including the one with Steven)
// that use an animated back pic.
static void PlayerHandleDrawTrainerPic(u32 battler)
{
    bool32 isFrontPic;
    s16 xPos, yPos;
    u32 trainerPicId;

    trainerPicId = PlayerGetTrainerBackPicId();
    if (gBattleTypeFlags & BATTLE_TYPE_MULTI)
    {
        if ((GetBattlerPosition(battler) & BIT_FLANK) != B_FLANK_LEFT) // Second mon, on the right.
            xPos = 90;
        else // First mon, on the left.
            xPos = 32;

        if (gBattleTypeFlags & BATTLE_TYPE_INGAME_PARTNER && gPartnerTrainerId != TRAINER_STEVEN_PARTNER && gPartnerTrainerId < TRAINER_CUSTOM_PARTNER)
        {
            xPos = 90;
            yPos = (8 - gTrainerFrontPicCoords[trainerPicId].size) * 4 + 80;
        }
        else
        {
            yPos = (8 - gTrainerBackPicCoords[trainerPicId].size) * 4 + 80;
        }

    }
    else
    {
        xPos = 80;
        yPos = (8 - gTrainerBackPicCoords[trainerPicId].size) * 4 + 80;
    }

    // Use front pic table for any tag battles unless your partner is Steven or a custom partner.
    if (gBattleTypeFlags & BATTLE_TYPE_INGAME_PARTNER && gPartnerTrainerId != TRAINER_STEVEN_PARTNER && gPartnerTrainerId < TRAINER_CUSTOM_PARTNER)
    {
        trainerPicId = PlayerGenderToFrontTrainerPicId(gSaveBlockPlayerPtr->playerGender);  /* FOUR_SAVE_BLOCKS */
        isFrontPic = TRUE;
    }
    else // Use back pic in all the other usual circumstances.
    {
        isFrontPic = FALSE;
    }

    BtlController_HandleDrawTrainerPic(battler, trainerPicId, isFrontPic, xPos, yPos, -1);
}

static void PlayerHandleTrainerSlide(u32 battler)
{
    u32 trainerPicId = PlayerGetTrainerBackPicId();
    BtlController_HandleTrainerSlide(battler, trainerPicId);
}

static void PlayerHandleTrainerSlideBack(u32 battler)
{
    BtlController_HandleTrainerSlideBack(battler, 50, TRUE);
}

static void PlayerHandlePaletteFade(u32 battler)
{
    BeginNormalPaletteFade(PALETTES_ALL, 2, 0, 16, RGB_BLACK);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleSuccessBallThrowAnim(u32 battler)
{
    BtlController_HandleSuccessBallThrowAnim(battler, gBattlerTarget, B_ANIM_BALL_THROW, TRUE);
}

void PlayerHandleBallThrowAnim(u32 battler)
{
    BtlController_HandleBallThrowAnim(battler, gBattlerTarget, B_ANIM_BALL_THROW, TRUE);
}

static void PlayerHandlePause(u32 battler)
{
    u8 timer = gBattleResources->bufferA[battler][1];

    while (timer != 0)
        timer--;

    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleMoveAnimation(u32 battler)
{
    BtlController_HandleMoveAnimation(battler);
}

static void PlayerHandlePrintString(u32 battler)
{
    BtlController_HandlePrintString(battler, TRUE);
}

static void PlayerHandlePrintSelectionString(u32 battler)
{
    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
        PlayerHandlePrintString(battler);
    else
        PlayerBufferExecCompleted(battler);
}

static void HandleChooseActionAfterDma3(u32 battler)
{
    if (!IsDma3ManagerBusyWithBgCopy())
    {
        gBattle_BG0_X = 0;
        gBattle_BG0_Y = DISPLAY_HEIGHT;
        if (gBattleStruct->aiDelayTimer != 0)
        {
            gBattleStruct->aiDelayFrames = gMain.vblankCounter1 - gBattleStruct->aiDelayTimer;
            gBattleStruct->aiDelayTimer = 0;
            #if DEBUG_AI_DELAY_TIMER
            {
                static const u8 sText_AIDelay[] = _("AI delay:\n{B_BUFF1} frames");
                PREPARE_HWORD_NUMBER_BUFFER(gBattleTextBuff1, 3, gBattleStruct->aiDelayFrames);
                BattleStringExpandPlaceholdersToDisplayedString(sText_AIDelay);
                BattlePutTextOnWindow(gDisplayedStringBattle, B_WIN_ACTION_PROMPT);
            }
            #endif // DEBUG_AI_DELAY_TIMER
        }
        gBattlerControllerFuncs[battler] = HandleInputChooseAction;
    }
}

static void PlayerHandleChooseAction(u32 battler)
{
    s32 i;

    PUSH_ASSISTANT_STATE2(BATTLE, CHOOSE_ACTION);

    gBattlerControllerFuncs[battler] = HandleChooseActionAfterDma3;

    if(gBattleTypeFlags & BATTLE_TYPE_TRAINER)
        BattlePutTextOnWindow(gText_TrainerBattleMenu, B_WIN_ACTION_MENU);
    else
        BattlePutTextOnWindow(gText_BattleMenu, B_WIN_ACTION_MENU);

    for (i = 0; i < 4; i++)
        ActionSelectionDestroyCursorAt(i);

    TryRestoreLastUsedBall();
    ActionSelectionCreateCursorAt(gActionSelectionCursor[battler], 0);
    PREPARE_MON_NICK_BUFFER(gBattleTextBuff1, battler, gBattlerPartyIndexes[battler]);
    BattleStringExpandPlaceholdersToDisplayedString(gText_WhatWillPkmnDo);
    BattlePutTextOnWindow(gDisplayedStringBattle, B_WIN_ACTION_PROMPT);
}

static void PlayerHandleYesNoBox(u32 battler)
{
    if (GetBattlerSide(battler) == B_SIDE_PLAYER)
    {
        HandleBattleWindow(YESNOBOX_X_Y, 0);
        BattlePutTextOnWindow(gText_BattleYesNoChoice, B_WIN_YESNO);
        gMultiUsePlayerCursor = 1;
        BattleCreateYesNoCursorAt(1);
        gBattlerControllerFuncs[battler] = PlayerHandleYesNoInput;
    }
    else
    {
        PlayerBufferExecCompleted(battler);
    }
}

static void HandleChooseMoveAfterDma3(u32 battler)
{
    if (!IsDma3ManagerBusyWithBgCopy())
    {
        gBattle_BG0_X = 0;
        gBattle_BG0_Y = DISPLAY_HEIGHT * 2;
        gBattlerControllerFuncs[battler] = HandleInputChooseMove;
    }
}

// arenaMindPoints is used here as a placeholder for a timer.

static void PlayerChooseMoveInBattlePalace(u32 battler)
{
    if (--*(gBattleStruct->arenaMindPoints + battler) == 0)
    {
#ifdef ROGUE_FEATURE_HQ_RANDOM
        gBattlePalaceMoveSelectionRngValue = gRngValue.seed;
#else
        gBattlePalaceMoveSelectionRngValue = gRngValue;
#endif
        BtlController_EmitTwoReturnValues(battler, BUFFER_B, 10, ChooseMoveAndTargetInBattlePalace(battler));
        PlayerBufferExecCompleted(battler);
    }
}

static u32 ChooseRandomMoveAndTarget(u32 battler)
{
    u32 moveTarget;
    struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
    u32 chosenMoveId = Random() % MAX_MON_MOVES;

    // Force the choiced move to be used
    {
        u16 i;
        u16 choicedMove = gBattleStruct->choicedMove[battler];

        if (choicedMove != MOVE_NONE && choicedMove != MOVE_UNAVAILABLE)
        {
            for(i = 0; i < MAX_MON_MOVES; ++i)
            {
                if(moveInfo->moves[i] == choicedMove)
                {
                    chosenMoveId = i;
                    break;
                }
            }
        }
    }

    // Ensure we have chosen a valid move
    while(moveInfo->moves[chosenMoveId] == MOVE_NONE)
    {
        chosenMoveId = Random() % MAX_MON_MOVES;
    }

    if (moveInfo->moves[chosenMoveId] == MOVE_CURSE)
    {
        if (moveInfo->monType1 != TYPE_GHOST && moveInfo->monType2 != TYPE_GHOST)
            moveTarget = MOVE_TARGET_USER;
        else
            moveTarget = MOVE_TARGET_SELECTED;
    }
    else
    {
        moveTarget = gBattleMoves[moveInfo->moves[chosenMoveId]].target;
    }

#ifdef ROGUE_EXPANSION
    if (CanMegaEvolve(battler) && !HasUsableZMove(battler))
    {
        chosenMoveId |= RET_MEGA_EVOLUTION;
    }
    else if (CanUltraBurst(battler))
    {
        chosenMoveId |= RET_ULTRA_BURST;
    }
    else if(IsViableZMove(battler, gBattleMons[battler].moves[chosenMoveId]))
    {
        QueueZMove(battler, gBattleMons[battler].moves[chosenMoveId]);
    }
    // Kleen | Leave the automatic player's Z option open on later turns.
    else if (gBattlerPartyIndexes[battler] == gPlayerPartyCount - 1 && !HasUsableZMove(battler))
    {
        if (CanDynamax(battler))
        {
            chosenMoveId |= RET_DYNAMAX;
        }
        else if (CanTerastallize(battler))
        {
            chosenMoveId |= RET_TERASTAL;
        }
    }
#endif

    if (moveTarget & MOVE_TARGET_USER)
        chosenMoveId |= (battler << 8);
    else if (moveTarget == MOVE_TARGET_SELECTED)
        chosenMoveId |= ((battler ^ BIT_SIDE) << 8);
    else
        chosenMoveId |= (GetBattlerAtPosition((GetBattlerPosition(battler) & BIT_SIDE) ^ BIT_SIDE) << 8);

    return chosenMoveId;
}

static void PlayerChooseMoveInAutoBattle(u32 battler)
{
    BtlController_EmitTwoReturnValues(battler, BUFFER_B, 10, ChooseRandomMoveAndTarget(battler));
    PlayerBufferExecCompleted(battler);
}

// Kleen | Reuse a button that is still sliding out, but reassign
// its position for the new battler. Place the lowest choice bit on the left.
static void ShowMoveGimmickButtons(u32 battler, u32 options)
{
    if (!IsMegaTriggerSpriteActive())
        gBattleStruct->mega.triggerSpriteId = 0xFF;
    if (!IsBurstTriggerSpriteActive())
        gBattleStruct->burst.triggerSpriteId = 0xFF;
    if (!IsDynamaxTriggerSpriteActive())
        gBattleStruct->dynamax.triggerSpriteId = 0xFF;
    if (!IsTeraTriggerSpriteActive())
        gBattleStruct->tera.triggerSpriteId = 0xFF;
    if (!IsZMoveTriggerSpriteActive())
        gBattleStruct->zmove.triggerSpriteId = 0xFF;

    if (options & MOVE_GIMMICK_TERA)
        CreateTeraTriggerSprite(battler, 0);
    if (options & MOVE_GIMMICK_MAX)
        CreateDynamaxTriggerSprite(battler, 0);
    gBattleStruct->zmove.viable = (options & MOVE_GIMMICK_Z) != 0;
    if (gBattleStruct->zmove.viable)
        CreateZMoveTriggerSprite(battler, TRUE);
    if (options & MOVE_GIMMICK_BURST)
        CreateBurstTriggerSprite(battler, 0);
    if (options & MOVE_GIMMICK_MEGA)
        CreateMegaTriggerSprite(battler, 0);
    LayoutMoveGimmickButtons(options);
}

static void PlayerHandleChooseMove(u32 battler)
{
#ifdef ROGUE_FEATURE_AUTOMATION
    if (Rogue_AutomationGetFlag(AUTO_FLAG_PLAYER_AUTO_PICK_MOVES))
    {
        gBattlerControllerFuncs[gActiveBattler] = PlayerChooseMoveInAutoBattle;
    }
    else
#endif
    if(IsCurseActive(EFFECT_AUTO_MOVE_SELECT) || Rogue_GetActiveCampaign() == ROGUE_CAMPAIGN_AUTO_BATTLER)
    {
        gBattlerControllerFuncs[battler] = PlayerChooseMoveInAutoBattle;
    }
    else if (gBattleTypeFlags & BATTLE_TYPE_PALACE)
    {
        *(gBattleStruct->arenaMindPoints + battler) = 8;
        gBattlerControllerFuncs[battler] = PlayerChooseMoveInBattlePalace;
    }
    else
    {
        struct ChooseMoveStruct *moveInfo = (struct ChooseMoveStruct *)(&gBattleResources->bufferA[battler][4]);
        PUSH_ASSISTANT_STATE2(BATTLE, CHOOSE_MOVE);
        // Kleen | Clear the previous cursor's toggles before drawing this one.
        SelectMoveGimmick(MOVE_GIMMICK_NONE);
        InitMoveSelectionsVarsAndStrings(battler);
        GetUsableZMoves(battler, moveInfo->moves);
        ShowMoveGimmickButtons(battler, GetMoveGimmickOptions(battler, gMoveSelectionCursor[battler]));
        gBattlerControllerFuncs[battler] = HandleChooseMoveAfterDma3;
    }
}

void InitMoveSelectionsVarsAndStrings(u32 battler)
{
    MoveSelectionDisplayMoveNames(battler);
    gMultiUsePlayerCursor = 0xFF;
    MoveSelectionCreateCursorAt(gMoveSelectionCursor[battler], 0);
    MoveSelectionDisplayPpString(battler);
    MoveSelectionDisplayPpNumber(battler);
    MoveSelectionDisplayMoveType(battler);
}

static void PlayerHandleChooseItem(u32 battler)
{
    s32 i;

    PUSH_ASSISTANT_STATE2(BATTLE, CHOOSE_ITEM);

    BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 0x10, RGB_BLACK);
    gBattlerControllerFuncs[battler] = OpenBagAndChooseItem;
    gBattlerInMenuId = battler;

    for (i = 0; i < ARRAY_COUNT(gBattlePartyCurrentOrder); i++)
        gBattlePartyCurrentOrder[i] = gBattleResources->bufferA[battler][1 + i];
}

static void PlayerHandleChoosePokemon(u32 battler)
{
    s32 i;

    PUSH_ASSISTANT_STATE2(BATTLE, CHOOSE_POKEMON);

    for (i = 0; i < ARRAY_COUNT(gBattlePartyCurrentOrder); i++)
        gBattlePartyCurrentOrder[i] = gBattleResources->bufferA[battler][4 + i];

    if (gBattleTypeFlags & BATTLE_TYPE_ARENA && (gBattleResources->bufferA[battler][1] & 0xF) != PARTY_ACTION_CANT_SWITCH
        && (gBattleResources->bufferA[battler][1] & 0xF) != PARTY_ACTION_CHOOSE_FAINTED_MON)
    {
        BtlController_EmitChosenMonReturnValue(battler, BUFFER_B, gBattlerPartyIndexes[battler] + 1, gBattlePartyCurrentOrder);
        PlayerBufferExecCompleted(battler);
    }
    else
    {
        gBattleControllerData[battler] = CreateTask(TaskDummy, 0xFF);
        gTasks[gBattleControllerData[battler]].data[0] = gBattleResources->bufferA[battler][1] & 0xF;
        *(&gBattleStruct->battlerPreventingSwitchout) = gBattleResources->bufferA[battler][1] >> 4;
        *(&gBattleStruct->prevSelectedPartySlot) = gBattleResources->bufferA[battler][2];
        *(&gBattleStruct->abilityPreventingSwitchout) = (gBattleResources->bufferA[battler][3] & 0xFF) | (gBattleResources->bufferA[battler][7] << 8);
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 0x10, RGB_BLACK);
        gBattlerControllerFuncs[battler] = OpenPartyMenuToChooseMon;
        gBattlerInMenuId = battler;
    }
}

static void PlayerHandleCmd23(u32 battler)
{
    BattleStopLowHpSound();
    BeginNormalPaletteFade(PALETTES_ALL, 2, 0, 16, RGB_BLACK);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleHealthBarUpdate(u32 battler)
{
    BtlController_HandleHealthBarUpdate(battler, TRUE);
}

void PlayerHandleExpUpdate(u32 battler)
{
    u8 monId = gBattleResources->bufferA[battler][1];
    s32 taskId, expPointsToGive;

    if (GetMonData(&gPlayerParty[monId], MON_DATA_LEVEL, NULL) >= MAX_LEVEL)  /* MON_DATA_ACCESS */
    {
        PlayerBufferExecCompleted(battler);
    }
    else
    {

        // RogueNote: exp
        LoadBattleBarGfx(1);
        expPointsToGive = T1_READ_32(&gBattleResources->bufferA[battler][2]);
        taskId = CreateTask(Task_GiveExpToMon, 10);
        gTasks[taskId].tExpTask_monId = monId;
        gTasks[taskId].tExpTask_gainedExp_1 = expPointsToGive;
        gTasks[taskId].tExpTask_gainedExp_2 = expPointsToGive >> 16;
        gTasks[taskId].tExpTask_battler = battler;
        gBattlerControllerFuncs[battler] = BattleControllerDummy;
    }
}

#undef tExpTask_monId
#undef tExpTask_battler
#undef tExpTask_gainedExp_1
#undef tExpTask_gainedExp_2
#undef tExpTask_frames

static void PlayerHandleStatusXor(u32 battler)
{
    u8 val = GetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_STATUS, NULL) ^ gBattleResources->bufferA[battler][1];  /* MON_DATA_ACCESS */

    SetMonData(&gPlayerParty[gBattlerPartyIndexes[battler]], MON_DATA_STATUS, &val);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleDMA3Transfer(u32 battler)
{
    u32 dstArg = gBattleResources->bufferA[battler][1]
            | (gBattleResources->bufferA[battler][2] << 8)
            | (gBattleResources->bufferA[battler][3] << 16)
            | (gBattleResources->bufferA[battler][4] << 24);
    u16 sizeArg = gBattleResources->bufferA[battler][5] | (gBattleResources->bufferA[battler][6] << 8);

    const u8 *src = &gBattleResources->bufferA[battler][7];
    u8 *dst = (u8 *)(dstArg);
    u32 size = sizeArg;

    while (1)
    {
        if (size <= 0x1000)
        {
            DmaCopy16(3, src, dst, size);
            break;
        }
        DmaCopy16(3, src, dst, 0x1000);
        src += 0x1000;
        dst += 0x1000;
        size -= 0x1000;
    }
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandlePlayBGM(u32 battler)
{
    PlayBGM(gBattleResources->bufferA[battler][1] | (gBattleResources->bufferA[battler][2] << 8));
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleTwoReturnValues(u32 battler)
{
    BtlController_EmitTwoReturnValues(battler, BUFFER_B, 0, 0);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleChosenMonReturnValue(u32 battler)
{
    BtlController_EmitChosenMonReturnValue(battler, BUFFER_B, 0, NULL);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleOneReturnValue(u32 battler)
{
    BtlController_EmitOneReturnValue(battler, BUFFER_B, 0);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleOneReturnValue_Duplicate(u32 battler)
{
    BtlController_EmitOneReturnValue_Duplicate(battler, BUFFER_B, 0);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleIntroTrainerBallThrow(u32 battler)
{
    const u32 *trainerPal = gTrainerBackPicPaletteTable[RoguePlayer_GetTrainerBackPic()].data;
    BtlController_HandleIntroTrainerBallThrow(battler, 0xD6F8, trainerPal, 31, Intro_TryShinyAnimShowHealthbox);
}

static void PlayerHandleDrawPartyStatusSummary(u32 battler)
{
    BtlController_HandleDrawPartyStatusSummary(battler, B_SIDE_PLAYER, TRUE);
}

static void PlayerHandleEndBounceEffect(u32 battler)
{
    EndBounceEffect(battler, BOUNCE_HEALTHBOX);
    EndBounceEffect(battler, BOUNCE_MON);
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleBattleAnimation(u32 battler)
{
    BtlController_HandleBattleAnimation(battler, FALSE);
}

static void PlayerHandleLinkStandbyMsg(u32 battler)
{
    RecordedBattle_RecordAllBattlerData(&gBattleResources->bufferA[battler][2]);
    switch (gBattleResources->bufferA[battler][1])
    {
    case LINK_STANDBY_MSG_STOP_BOUNCE:
        PrintLinkStandbyMsg();
        // fall through
    case LINK_STANDBY_STOP_BOUNCE_ONLY:
        EndBounceEffect(battler, BOUNCE_HEALTHBOX);
        EndBounceEffect(battler, BOUNCE_MON);
        break;
    case LINK_STANDBY_MSG_ONLY:
        PrintLinkStandbyMsg();
        break;
    }
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleResetActionMoveSelection(u32 battler)
{
    switch (gBattleResources->bufferA[battler][1])
    {
    case RESET_ACTION_MOVE_SELECTION:
        gActionSelectionCursor[battler] = 0;
        gMoveSelectionCursor[battler] = 0;
        break;
    case RESET_ACTION_SELECTION:
        gActionSelectionCursor[battler] = 0;
        break;
    case RESET_MOVE_SELECTION:
        gMoveSelectionCursor[battler] = 0;
        break;
    }
    PlayerBufferExecCompleted(battler);
}

static void PlayerHandleEndLinkBattle(u32 battler)
{
    RecordedBattle_RecordAllBattlerData(&gBattleResources->bufferA[battler][4]);
    gBattleOutcome = gBattleResources->bufferA[battler][1];
    gSaveBlockPlayerPtr->frontier.disableRecordBattle = gBattleResources->bufferA[battler][2];  /* FOUR_SAVE_BLOCKS */
    FadeOutMapMusic(5);
    BeginFastPaletteFade(3);
    PlayerBufferExecCompleted(battler);
    gBattlerControllerFuncs[battler] = SetBattleEndCallbacks;
}

static void Controller_WaitForDebug(u32 battler)
{
    if (gMain.callback2 == BattleMainCB2 && !gPaletteFade.active)
    {
        PlayerBufferExecCompleted(battler);
    }
}

static void PlayerHandleBattleDebug(u32 battler)
{
    BeginNormalPaletteFade(-1, 0, 0, 0x10, 0);
    SetMainCallback2(CB2_BattleDebugMenu);
    gBattlerControllerFuncs[battler] = Controller_WaitForDebug;
}
