#include "global.h"
#include "admg_native_save.h"
#include "constants/admg_state_ids.h"
#include "event_data.h"
#include "field_player_avatar.h"
#include "item.h"
#include "main.h"
#include "malloc.h"
#include "overworld.h"
#include "pokeblock.h"
#include "random.h"
#include "safari_zone.h"
#include "save.h"
#include "script.h"
#include "strings.h"
#include "string_util.h"
#include "tv.h"
#include "constants/game_stat.h"
#include "constants/items.h"
#include "constants/map_groups.h"
#include "field_screen_effect.h"

struct SafariData
{
    u8 startingBalls; // UI only supports up to 99 max balls
    enum SafariActions actions:6;
    u8 noEscape:1; // prevents the player from using Escape Rope or field moves like Dig/Teleport/Fly to exit the safari
    u8 exitWarpOnWhiteout:1; // if the players whiteouts, return them to the exit warp instead of the last pokecenter
    u16 padding;
    u16 startingSteps;
    u16 catchMultiplier; // value will be divided by 100 so 150 is a 1.5 multiplier
    struct WarpData exitWarp;
};

#include "data/safaris.h"

#define POKEFEEDER_STEP_DURATION 300 // How many steps do pokefeeder stay active

// Manhattan distance, in tiles, that a Pokeblock feeder lures wild Pokemon from.
// Set to POKEFEEDER_RANGE_WHOLE_MAP for the feeder to cover its entire map.
#define POKEFEEDER_RANGE_WHOLE_MAP -1
#define POKEFEEDER_RANGE POKEFEEDER_RANGE_WHOLE_MAP

EWRAM_DATA static enum SafariEvents sActiveSafari = 0;
EWRAM_DATA static u8 sNumSafariBalls = 0;
EWRAM_DATA static u8 sSafariZoneCaughtMons = 0;
EWRAM_DATA static u8 sSafariZonePkblkUses = 0;
EWRAM_DATA static u16 sSafariZoneStepCounter = 0;
EWRAM_DATA static struct PokeblockFeeder sPokeblockFeeders[NUM_POKEBLOCK_FEEDERS] = {0};
EWRAM_DATA struct ADMG_SafariState gADMG_SafariState = {0}; // the section as saved or loaded

static void ClearAllPokeblockFeeders(void);
static bool32 DecrementFeederStepCounters(void);

bool32 GetSafariZoneFlag(void)
{
    return sActiveSafari != SAFARI_EVENT_NONE;
}

void ResetSafariZoneFlag(void)
{
    sActiveSafari = SAFARI_EVENT_NONE;
}

void ADMG_ResetSafari(void)
{
    sActiveSafari = SAFARI_EVENT_NONE;
    sNumSafariBalls = 0;
    sSafariZoneCaughtMons = 0;
    sSafariZonePkblkUses = 0;
    sSafariZoneStepCounter = 0;
    memset(sPokeblockFeeders, 0, sizeof(sPokeblockFeeders));
}

void ADMG_GetSafariSaveRegion(struct ADMG_SaveRegion *region)
{
    memset(&gADMG_SafariState, 0, sizeof(gADMG_SafariState));
    if (OW_ALLOW_SAFARI_SAVING && GetSafariZoneFlag())
    {
        gADMG_SafariState.activeSafari = sActiveSafari;
        gADMG_SafariState.numSafariBalls = sNumSafariBalls;
        gADMG_SafariState.safariZoneCaughtMons = sSafariZoneCaughtMons;
        gADMG_SafariState.safariZonePkblkUses = sSafariZonePkblkUses;
        gADMG_SafariState.safariZoneStepCounter = sSafariZoneStepCounter;
        memcpy(gADMG_SafariState.pokeblockFeeders, sPokeblockFeeders, sizeof(sPokeblockFeeders));
    }
    *region = (struct ADMG_SaveRegion){ADMG_SAVE_SECTION_SAFARI, &gADMG_SafariState, sizeof(gADMG_SafariState)};
}

u8 ADMG_LoadSafari(u8 slotStatus)
{
    struct ADMG_SaveRegion region = {ADMG_SAVE_SECTION_SAFARI, &gADMG_SafariState, sizeof(gADMG_SafariState)};
    u8 status = slotStatus;

    memset(&gADMG_SafariState, 0, sizeof(gADMG_SafariState));
    if (slotStatus == SAVE_STATUS_OK)
    {
        status = ADMG_NativeSaveRead(&region, 1);
        if (status == SAVE_STATUS_EMPTY) // a save from before the section
            status = SAVE_STATUS_OK;
        if (status != SAVE_STATUS_OK || gADMG_SafariState.activeSafari >= SAFARI_EVENT_COUNT)
            memset(&gADMG_SafariState, 0, sizeof(gADMG_SafariState));
    }

    // The option isn't read here: a player who saved in a Safari is still in it if the option has been turned off since
    sActiveSafari = gADMG_SafariState.activeSafari;
    sNumSafariBalls = gADMG_SafariState.numSafariBalls;
    sSafariZoneCaughtMons = gADMG_SafariState.safariZoneCaughtMons;
    sSafariZonePkblkUses = gADMG_SafariState.safariZonePkblkUses;
    sSafariZoneStepCounter = gADMG_SafariState.safariZoneStepCounter;
    memcpy(sPokeblockFeeders, gADMG_SafariState.pokeblockFeeders, sizeof(sPokeblockFeeders));
    return status;
}

// Upstream keeps the Safari warp state in VAR_SAFARI_WARP_STATE. Kanto's maps keep their variables in the Kanto bank,
// so a Kanto Safari keeps its state in the Kanto entrance's variable, and Hoenn's entrance never sees it
void SetSafariWarpState(u32 state)
{
    if (sActiveSafari == SAFARI_EVENT_KANTO)
        VarSet(ADMG_KANTO_VAR_MAP_SCENE_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE, state);
    else
        VarSet(VAR_SAFARI_WARP_STATE, state);
}

void ClearSafariWarpState(void)
{
    VarSet(VAR_SAFARI_WARP_STATE, 0);
    VarSet(ADMG_KANTO_VAR_MAP_SCENE_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE, 0);
}

void EnterSafariMode(enum SafariEvents safariId)
{
    assertf(!GetSafariZoneFlag(), "Game is already in a safari")
    {
        return;
    }
    assertf(SAFARI_EVENT_NONE < safariId && safariId < SAFARI_EVENT_COUNT , "Trying to enter undefined safari zone %d", safariId)
    {
        return;
    }
    // Multi-catching is allowed via IsNuzlockeCaptureSuspended(); FLAG_START_NUZLOCKE
    // must stay set so deaths, revive blocking and the PC rules keep applying.
    IncrementGameStat(GAME_STAT_ENTERED_SAFARI_ZONE);
    sActiveSafari = safariId;
    SetSafariWarpState(SAFARI_WARP_ENTERING);
    sNumSafariBalls = sSafariZones[safariId].startingBalls;
    assertf(sNumSafariBalls < 100, "\nStarting Safari Ball count set to %d\n"
                                    "UI was not designed to support 3 digit values for safari ball count",
                                    sNumSafariBalls);
    sSafariZoneStepCounter = sSafariZones[safariId].startingSteps;
    sSafariZoneCaughtMons = 0;
    sSafariZonePkblkUses = 0;
    ClearAllPokeblockFeeders();
    // The Safari Balls are thrown from the Bag
    if (sSafariZones[safariId].actions == SAFARI_ACTIONS_HNS)
        AddBagItem(ITEM_SAFARI_BALL, sNumSafariBalls);
}

void SetSafariExitWarp(void)
{
    SetWarpDestinationFromWarpData(sSafariZones[sActiveSafari].exitWarp);
}

void ExitSafariMode(void)
{
    TryPutSafariFanClubOnAir(sSafariZoneCaughtMons, sSafariZonePkblkUses);
    SetSafariExitWarp();
    // Flying out has already ended the Safari by now, so don't ask which one is active
    if (IS_HNS)
    {
        u32 remaining = CountTotalItemQuantityInBag(ITEM_SAFARI_BALL);
        if (remaining > 0)
            RemoveBagItem(ITEM_SAFARI_BALL, remaining);
    }
    ResetSafariZoneFlag();
    ClearAllPokeblockFeeders();
    sNumSafariBalls = 0;
    sSafariZoneStepCounter = 0;
}

bool32 ShouldRetireFromSafariOnWhiteout(void)
{
    return sSafariZones[sActiveSafari].exitWarpOnWhiteout;
}

bool32 CannotEscapeSafari(void)
{
    return sSafariZones[sActiveSafari].noEscape;
}

bool8 SafariZoneTakeStep(void)
{
    if (GetSafariZoneFlag() == FALSE)
    {
        return FALSE;
    }

    bool32 pokeblockRanOut = DecrementFeederStepCounters();
    if (--sSafariZoneStepCounter == 0)
    {
        ScriptContext_SetupScript(SafariZone_EventScript_TimesUp);
        return TRUE;
    }
    if (pokeblockRanOut)
    {
        ScriptContext_SetupScript(SafariZone_EventScript_PokeblockGone);
        return TRUE;
    }
    return FALSE;
}

void SafariZoneRetirePrompt(void)
{
    ScriptContext_SetupScript(SafariZone_EventScript_RetirePrompt);
}

static void ClearPokeblockFeeder(u8 index)
{
    memset(&sPokeblockFeeders[index], 0, sizeof(struct PokeblockFeeder));
}

static void ClearAllPokeblockFeeders(void)
{
    memset(sPokeblockFeeders, 0, sizeof(sPokeblockFeeders));
}

void GetPokeblockFeederInFront(void)
{
    s16 x, y;
    u16 i;

    if (OW_DISABLE_POKEFEEDERS)
    {
        gSpecialVar_Result = -1;
        return;
    }

    GetXYCoordsOneStepInFrontOfPlayer(&x, &y);

    for (i = 0; i < NUM_POKEBLOCK_FEEDERS; i++)
    {
        // An unused feeder slot is all zeroes, so skip it before comparing coords.
        if (sPokeblockFeeders[i].stepCounter == 0)
            continue;

        if (gSaveBlock1Ptr->location.mapId == sPokeblockFeeders[i].mapId
         && sPokeblockFeeders[i].x == x
         && sPokeblockFeeders[i].y == y)
        {
            gSpecialVar_Result = i;
            StringCopy(gStringVar1, gPokeblockNames[sPokeblockFeeders[i].pokeblock.color]);
            return;
        }
    }

    gSpecialVar_Result = -1;
}

void GetPokeblockFeederWithinRange(void)
{
    s16 x, y;
    u16 i;

    if (OW_DISABLE_POKEFEEDERS)
    {
        gSpecialVar_Result = -1;
        return;
    }

    PlayerGetDestCoords(&x, &y);

    for (i = 0; i < NUM_POKEBLOCK_FEEDERS; i++)
    {
        // An unused feeder slot is all zeroes, so skip it before comparing the map.
        if (sPokeblockFeeders[i].stepCounter == 0)
            continue;

        if (gSaveBlock1Ptr->location.mapId != sPokeblockFeeders[i].mapId)
            continue;

        // Distance from the Pokeblock feeder. Measured from the player's own coords each
        // time, so that a second feeder on the same map is still compared correctly.
        s16 dx = abs(x - sPokeblockFeeders[i].x);
        s16 dy = abs(y - sPokeblockFeeders[i].y);
        if (POKEFEEDER_RANGE != POKEFEEDER_RANGE_WHOLE_MAP && (dx + dy) > POKEFEEDER_RANGE)
            continue;

        gSpecialVar_Result = i;
        return;
    }

    gSpecialVar_Result = -1;
}

struct Pokeblock *SafariZoneGetActivePokeblock(void)
{
    GetPokeblockFeederWithinRange();

    if (gSpecialVar_Result >= NUM_POKEBLOCK_FEEDERS) // -1 when no feeder is in range
        return NULL;
    else
        return &sPokeblockFeeders[gSpecialVar_Result].pokeblock;
}

void SafariZoneActivatePokeblockFeeder(u8 pkblId)
{
    s16 x, y;
    u8 i;

    if (OW_DISABLE_POKEFEEDERS)
        return;

    for (i = 0; i < NUM_POKEBLOCK_FEEDERS; i++)
    {
        // Find free entry in sPokeblockFeeders
        if (sPokeblockFeeders[i].mapId == 0
         && sPokeblockFeeders[i].x == 0
         && sPokeblockFeeders[i].y == 0)
        {
            // Initialize Pokeblock feeder
            GetXYCoordsOneStepInFrontOfPlayer(&x, &y);
            sPokeblockFeeders[i].mapId = gSaveBlock1Ptr->location.mapId;
            sPokeblockFeeders[i].pokeblock = gSaveBlock1Ptr->pokeblocks[pkblId];
            sPokeblockFeeders[i].stepCounter = POKEFEEDER_STEP_DURATION;
            sPokeblockFeeders[i].x = x;
            sPokeblockFeeders[i].y = y;
            return;
        }
    }
    errorf("Could not find a free pokefeeder to activate");
}

// Returns TRUE if a feeder on the map the player is currently on ran out this step,
// so that the caller can show a message. Feeders that run out on another map expire
// silently, since the player has no way of seeing them.
static bool32 DecrementFeederStepCounters(void)
{
    u8 i;
    bool32 expiredHere = FALSE;

    for (i = 0; i < NUM_POKEBLOCK_FEEDERS; i++)
    {
        if (sPokeblockFeeders[i].stepCounter != 0)
        {
            sPokeblockFeeders[i].stepCounter--;
            if (sPokeblockFeeders[i].stepCounter == 0)
            {
                if (gSaveBlock1Ptr->location.mapId == sPokeblockFeeders[i].mapId)
                {
                    // Copy the name out before the feeder is wiped, for the message.
                    StringCopy(gStringVar1, gPokeblockNames[sPokeblockFeeders[i].pokeblock.color]);
                    expiredHere = TRUE;
                }
                ClearPokeblockFeeder(i);
            }
        }
    }

    return expiredHere;
}

u32 GetPokeblockFeederNature(void)
{
    u8 natures[NUM_NATURES];
    struct Pokeblock *safariPokeblock;
    if (!RandomPercentage(RNG_POKEBLOCK_FEEDER_FORCE_NATURE, OW_POKEFEEDER_FORCE_NATURE_CHANCE))
        return NUM_NATURES;

    safariPokeblock = SafariZoneGetActivePokeblock();
    if (safariPokeblock == NULL)
        return NUM_NATURES;

    // The following code is lifted directly from pret and should not be modified by Expansion maintainers
    // The code is a bad shuffle implementation resulting in quirky but well documented nature distribution
    // and the senate wanted to preserve the vanilla behavior of pokeblock feeders
    // Expansion users are free to modify this code to suit their hack
    // start pret code
    for (u32 i = 0; i < NUM_NATURES; i++)
        natures[i] = i;
    if (IS_HNS)
    {
        Shuffle(natures, NUM_NATURES, sizeof(natures[0])); // every nature is equally likely
    }
    else
    {
        for (u32 i = 0; i < NUM_NATURES - 1; i++)
        {
            for (u32 j = i + 1; j < NUM_NATURES; j++)
            {
                if (Random() & 1)
                {
                    u8 temp;
                    SWAP(natures[i], natures[j], temp);
                }
            }
        }
    }
    for (u32 i = 0; i < NUM_NATURES; i++)
    {
        if (PokeblockGetGain(natures[i], safariPokeblock) > 0)
            return natures[i];
    }
    // end pret code
    return NUM_NATURES;
}

void PrepareStartMenuSafariString()
{
    if (GetSafariActions() == SAFARI_ACTIONS_HNS)
    {
        ConvertIntToDecimalStringN(gStringVar1, sNumSafariBalls, STR_CONV_MODE_RIGHT_ALIGN, 2);
        StringExpandPlaceholders(gStringVar4, gText_SafariBallStock);
        return;
    }

    ConvertIntToDecimalStringN(gStringVar1, sSafariZoneStepCounter, STR_CONV_MODE_RIGHT_ALIGN, 3);
    ConvertIntToDecimalStringN(gStringVar2, sSafariZones[sActiveSafari].startingSteps, STR_CONV_MODE_RIGHT_ALIGN, 3);
    ConvertIntToDecimalStringN(gStringVar3, sNumSafariBalls, STR_CONV_MODE_RIGHT_ALIGN, 2);
    StringExpandPlaceholders(gStringVar4, gText_MenuSafariStats);
}

bool32 IsSafariEnding(void)
{
    if (!GetSafariZoneFlag())
        return FALSE;
    if (sNumSafariBalls > 0)
        return FALSE;
    return TRUE;
}

bool32 DoesSafariUsePlayerPokemon(void)
{
    switch (sSafariZones[sActiveSafari].actions)
    {
    case SAFARI_ACTIONS_RSE:
    case SAFARI_ACTIONS_FRLG:
    case SAFARI_ACTIONS_HNS:
        return FALSE;
    default:
        return TRUE;
    }
}

u32 GetSafariZoneBallMultiplier(void)
{
    return sSafariZones[sActiveSafari].catchMultiplier;
}

u32 GetSafariBallCount(void)
{
    return sNumSafariBalls;
}

void DecrementSafariBalls(void)
{
    sNumSafariBalls--;
}

enum SafariActions GetSafariActions(void)
{
    return sSafariZones[sActiveSafari].actions;
}

void IncrementSafariValuesPostBattle(u32 pokeblocksUsed, bool32 wasMonCaught)
{
    sSafariZonePkblkUses += pokeblocksUsed;
    if (wasMonCaught)
        sSafariZoneCaughtMons++;
}

bool8 ScrCmd_getactivesafari(struct ScriptContext * ctx)
{
    gSpecialVar_Result = sActiveSafari;
    return FALSE;
}
