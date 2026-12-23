"""Close boots, cloth, effort and hit edits for the playable survivor, in seconds."""


def player_sounds(c, layer):
    out = {}
    # Use separate left/right passes on each floor. The run takes have a much
    # shorter decay than the walk takes. End each cut before the next heel.
    heels = {
        "Hard": ((.16, .96, 1.74), (3.68, 3.98, 4.26)),
        "Dirt": ((.30, 1.06, 1.82), (3.72, 3.96, 4.44)),
        "Wood": ((.14, .90, 1.62), (3.68, 4.10, 4.52)),
        "Metal": ((.72, 1.42, 2.14), (3.64, 3.88, 4.16)),
    }
    scuffs = ((6.39, 7.09), (7.19, 7.92), (8.02, 8.67))
    soft = ((6.99, 7.51), (7.59, 8.22), (8.26, 8.77))
    for surface, (walk, run) in heels.items():
        name = "Boot" + surface
        for i, letter in enumerate("ABC"):
            sole = c("BootHard", *scuffs[i], 1.26)
            rub = c("BootMetal", *soft[i], 1.24)
            heel = c(name, walk[i] - .10, walk[i] + .42)
            strike = c(name, run[i] - .093, run[i] + (.25 if surface == "Wood" else .13))
            # On stone, mix a little loose grit under the solid impact.
            toe = c("BootDirt", (.16, .92, 1.64)[i], (.62, 1.4, 2.11)[i]) if surface == "Hard" else sole
            grit = .15 if surface == "Hard" else .09
            out["Walk"+surface+letter] = layer((0, 1., heel), (.027, grit, toe), (0, .061, rub))
            out["Run"+surface+letter] = layer((0, 1., strike), (.012, grit, toe),
                                                (.013, .073, c("WallGear", 9.30, 9.75, 1.47)))
            out["Sneak"+surface+letter] = layer((0, .19, rub), (.01, .12, sole),
                                                  (.036, .74, c(name, walk[i] - .085, walk[i]+.37, .90)))

    out["JumpOff"] = layer((0, .93, c("WallGear", .12, .89, 1.14)),
                           (.04, .62, c("SurvivorFX", 1.55, 1.92, 1.08)))
    out["VaultGrip"] = layer((0, .97, c("WallGear", 1.76, 2.36)), (.06, .74, c("WallGear", 5.19, 5.77, .87)))
    out["VaultPush"] = layer((0, .72, c("BootMetal", 7.53, 8.2, 1.32)),
                             (.026, .87, c("SurvivorFX", 13.14, 13.65)), (.072, .53, c("WallGear", 3.49, 3.92, 1.21)))
    out["VaultLand"] = layer((0, .76, c("BootHard", 2.44, 2.89)), (.044, .88, c("WallGear", 11.07, 11.63)),
                              (.08, .35, c("BootDirt", 2.39, 2.99)))
    out["LandLight"] = layer((0, .86, c("BootHard", .87, 1.32)), (.062, .79, c("BootHard", .09, .47, 1.06)),
                              (.07, .58, c("WallGear", 9.26, 9.83, .91)))
    out["LandHeavy"] = layer((0, .92, c("BootHard", 1.64, 2.07, .7)), (.02, .87, c("WallGear", 7.12, 8.02, .86)),
                              (.11, .38, c("CoatHits", 7.23, 7.95, .76)))
    out["CrouchDown"] = layer((0, .88, c("BootMetal", 7.48, 8.21, .94)), (.10, .45, c("CoatHits", 7.30, 7.83)))
    out["StandUp"] = layer((0, .86, c("WallGear", 9.24, 9.84, .93)), (.037, .72, c("BootMetal", 8.26, 8.87)))
    out["JetStart"] = layer((0, .65, c("Vtol", .16, 1.68, 1.28)), (.16, .64, c("Venting", .20, .52, .69)))
    out["JetStop"] = layer((0, .59, c("Venting", .18, .52, .63)), (.15, .55, c("CoatHits", 7.26, 7.98, .83)))
    out["MaskOn"] = layer((0, .62, c("CoatHits", 7.32, 7.95, 1.24)), (.1, .49, c("Venting", 0, .36, .86)))
    out["MaskOff"] = layer((0, .65, c("Edges", 1.63, 2.24, 1.4)), (.04, .74, c("SurvivorFX", 1.5, 1.96, .91)))

    # Play a short pair of breaths on demand. Keeping these dry and separate
    # allows the player to interrupt one immediately when taking damage.
    out["WindedA"] = c("SurvivorFX", 13.67, 14.94)
    out["WindedB"] = c("SurvivorFX", 14.96, 16.25)
    out["HitCoat"] = c("CoatHits", .3, 1.06, .92)
    out["HitArmor"] = layer((0, 1., c("CoatHits", 3.16, 3.87, .78)),
                             (.044, .37, c("BootMetal", 2.66, 3.23, .79)))
    out["HurtA"] = c("SurvivorFX", 3.23, 3.87, .91)
    out["HurtB"] = c("SurvivorFX", 4.79, 5.43, .87)
    out["HurtHeavy"] = layer((0, .9, c("SurvivorFX", 6.05, 6.73, .85)), (.26, .49, c("SurvivorFX", 16.23, 17.02)))
    out["Downed"] = layer((0, .97, c("SurvivorFX", 7.93, 9.13, .86)),
                          (.62, .60, c("CoatHits", 5.02, 5.94, .72)), (.78, .39, c("WallGear", 9.31, 9.96, .75)))
    out["Recover"] = layer((0, .83, c("SurvivorFX", 11.22, 12.06)), (.38, .52, c("SurvivorFX", 14.3, 14.94, .86)))
    return out
