static const struct SafariData sSafariZones[SAFARI_EVENT_COUNT] = {
    [SAFARI_EVENT_NONE] = {0},
    [SAFARI_EVENT_HOENN] = {
        .actions = SAFARI_ACTIONS_RSE,
        .startingBalls = 30,
        .startingSteps = 500,
        .catchMultiplier = 150,
        .exitWarp = {
            .mapGroup = MAP_GROUP(MAP_ROUTE121_SAFARI_ZONE_ENTRANCE),
            .mapNum = MAP_NUM(MAP_ROUTE121_SAFARI_ZONE_ENTRANCE),
            .warpId = 0
        }
    },
    [SAFARI_EVENT_KANTO] = {
        .actions = SAFARI_ACTIONS_FRLG,
        .startingBalls = 30,
        .startingSteps = 600,
        .catchMultiplier = 150,
        .exitWarp = {
            .mapGroup = MAP_GROUP(MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE),
            .mapNum = MAP_NUM(MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE),
            .warpId = 0
        }
    },
    [SAFARI_EVENT_JOHTO_HNS] = {
        .actions = SAFARI_ACTIONS_HNS,
        .startingBalls = 30,
        .startingSteps = 1000,
        .catchMultiplier = 100, // B_SAFARI_BALL_MODIFIER already raises the Safari Ball's rate, and the other balls keep their own
        .exitWarp = {
            .mapGroup = MAP_GROUP(MAP_SAFARI_ZONE_GATE_SAFARI_ZONE_ENTRANCE_HNS),
            .mapNum = MAP_NUM(MAP_SAFARI_ZONE_GATE_SAFARI_ZONE_ENTRANCE_HNS),
            .warpId = WARP_ID_NONE,
            .x = 9,
            .y = 3,
        }
    },
    [SAFARI_EVENT_KANTO_HNS] = {
        .actions = SAFARI_ACTIONS_HNS,
        .startingBalls = 30,
        .startingSteps = 1000,
        .catchMultiplier = 100, // B_SAFARI_BALL_MODIFIER already raises the Safari Ball's rate, and the other balls keep their own
        .exitWarp = {
            .mapGroup = MAP_GROUP(MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE_HNS),
            .mapNum = MAP_NUM(MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE_HNS),
            .warpId = WARP_ID_NONE,
            .x = 5,
            .y = 6,
        }
    },
};
