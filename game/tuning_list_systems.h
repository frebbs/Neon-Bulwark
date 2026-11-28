/* =============================================================================
 * game/tuning_list_systems.h: one part of the game's list of tuned numbers:
 * power-ups and bonuses, the wave generator, the demo bot, and the tables with a column per type
 *
 * The list is game/tuning_list.h, which includes this file and says what TF,
 * TI, TFA and TIA mean. It is split into parts only to keep each file a
 * readable size (the size limit is 800 lines). Like the list itself this
 * file has no #pragma once on purpose: it is included several times, each
 * time with the macros defined differently.
 * ============================================================================= */

TSECTION("Power-ups, combo, medals, lives")
TI(pickup_max_falling, 0, 8,
   "never more capsules than this in play")
TF(pickup_pity_chance, 0.0f, 1.0f,
   "drop chance added per kill without a drop (so a dry spell ends)")
TI(bomb_pity_drops, 0, 60,
   "M11: never more capsules than this in a row without a smart bomb")
TI(storage_full_score, 0, 1000,
   "a special caught with every slot full")
TF(slowmo_factor, 0.0f, 1.0f,
   "the enemy side runs at this speed")
TF(shield_pop_invuln, 0.0f, 4.9f,
   "seconds of safety after the shield pops")
TF(smart_bomb_boss, 0.0f, 1.2f,
   "the smart bomb takes this share of a boss's health")
TF(combo_window, 0.0f, 8.0f,
   "seconds allowed between two kills of a chain")
TI(first_life_score, 0, 80000,
   "the first extra life comes at this score")
TI(life_score_step, 0, 200000,
   "after the first, an extra life every this many points")
TI(extra_lives_max, 0, 8,
   "lives can go up to the starting number (world_start_lives, ship included) + this")
TI(one_up_at_cap_score, 0, 4000,
   "a 1-UP caught with lives already at the cap")
TF(medal_chance, 0.0f, 1.0f,
   "chance that a kill drops a medal")
TI(medal_max_falling, 0, 12,
   "never more medals than this falling at once")
TI(medal_value, 0, 400,
   "x the chain: 100, 200, 300...")
TI(medal_chain_cap, 0, 80,
   "the medal chain stops growing at this (100 x it = the best medal)")
TF(carrier_chance, 0.0f, 1.0f,
   "a formation wave has a carrier: about 2 waves in 3")
TI(carrier_score, 0, 2000,
   "points for shooting down the bonus carrier")
TF(upgrade_input_delay, 0.0f, 3.3f,
   "the pick screen ignores FIRE this long (you were just firing)")
TF(magnet_range, 0.0f, 720.0f,
   "+ 100 per rank: how close a capsule must be to drift")
TF(magnet_pull, 0.0f, 640.0f,
   "+ 100 per rank: sideways drift, units per second")
TF(carrier_y, 0.0f, 520.0f,
   "flies between the HUD and the formation")
TF(carrier_speed, 0.0f, 920.0f,
   "units per second: about 9 s to cross")
TF(carrier_hit_w, 0.0f, 340.0f,
   "width of the carrier's hit box")
TF(carrier_hit_h, 0.0f, 130.0f,
   "height of the carrier's hit box")
TF(pickup_size, 0.0f, 130.0f,
   "drawn size, and the catch box (generous on purpose)")
TF(pickup_fall_speed, 0.0f, 680.0f,
   "how fast capsules fall, units per second")
TF(pickup_ground_time, 0.0f, 12.0f,
   "seconds it lies on the ground before fading")
TF(slowmo_time, 0.0f, 24.0f,
   "seconds slow-mo lasts (the drones' time is DRONE_TIME, player.h)")

TF(upgrade_medal_bonus, 0.0f, 2.0f,
   "medal value bonus per MEDALS upgrade rank (0.5 = +50 percent)")

TF(bomb_weight_pressure, 0.0f, 44.0f,
   "smart bomb drop weight added at full wave pressure (of about 100)")

TF(upgrade_lucky_bonus, 0.0f, 1.0f,
   "capsule drop chance bonus per LUCKY upgrade rank (0.25 = +25 percent)")

TF(magnet_range_per_rank, 0.0f, 400.0f,
   "magnet range added per MAGNET upgrade rank (units)")

TF(magnet_pull_per_rank, 0.0f, 400.0f,
   "magnet pull speed added per MAGNET upgrade rank (units per second)")

TF(pickup_catch_width, 0.0f, 5.0f,
   "catch box width, x the capsule size")

TF(carrier_time_min, 0.0f, 40.0f,
   "earliest the bonus carrier appears in a wave (seconds)")

TF(carrier_time_max, 0.0f, 100.0f,
   "latest the bonus carrier appears in a wave (seconds)")

TF(upgrade_speed_bonus, 0.0f, 0.4f,
   "ship speed bonus per SPEED upgrade rank (0.1 = +10 percent)")

TF(upgrade_cooldown_cut, 0.0f, 0.4f,
   "gun cooldown cut per COOLDOWN upgrade rank (0.1 = 10 percent shorter)")

TF(upgrade_duration_bonus, 0.0f, 1.0f,
   "power-up duration bonus per DURATION upgrade rank (0.25 = +25 percent)")

TF(pickup_sway_rate, 0.0f, 12.0f,
   "how fast a falling capsule sways side to side, radians per second")

TIA(pickup_weight, 10, 0, 64,
    "how often each capsule drops, against the others (a weight, not a percent)", "rapid spread laser shield drones bomb slowmo repair one_up medal")

TFA(pickup_drop_chance, 13, 0.0f, 4.0f,
    "chance that a destroyed enemy drops a capsule, by enemy type (x the difficulty's drop rate)", "ray hex shard diver shielded splitter splitling gunner drone escort teleporter kamikaze elite")

TIA(combo_kills_for, 9, 0, 196,
    "kills in a chain needed for each combo multiplier (x2 at 4 kills...)", "x0 x1 x2 x3 x4 x5 x6 x7 x8")

TF(pickup_sway_speed, 0.0f, 120.0f,
   "top sideways speed of a falling capsule's sway, units per second")

TF(pickup_draw_size, 0.0f, 180.0f,
   "drawn size of a capsule")
TF(carrier_margin, 0.0f, 480.0f,
   "the carrier starts and ends this far off the screen edge")

TF(medal_drop_offset_x, 0.0f, 72.0f,
   "a medal drops this far right of a capsule from the same enemy, units")
TI(fx_sparks_pickup, 0, 64,
   "sparks when the ship catches a pickup, count")
TI(medal_chain_max, 1, 9999,
   "the medal chain stops counting here")
TI(fx_smart_bomb_spark_every, 0, 12,
   "every n-th enemy shot cleared by a smart bomb leaves sparks")
TI(fx_sparks_smart_bomb_shot, 0, 8,
   "sparks per enemy shot cleared by a smart bomb, count")
TF(smart_bomb_top_margin, 0.0f, 160.0f,
   "enemies more than this far above the screen top escape a smart bomb, units")
TI(fx_sparks_smart_bomb, 0, 160,
   "sparks around the ship when a smart bomb goes off, count")
TI(fx_sparks_repair, 0, 56,
   "sparks on each wall a repair pickup restores, count")
TI(fx_sparks_shield_pop, 0, 96,
   "sparks when the ship shield breaks, count")
TI(fx_sparks_carrier_destroyed, 0, 80,
   "sparks when the carrier is destroyed, count")
TF(carrier_drop_y, 0.0f, 120.0f,
   "the carrier cargo capsule drops this far below it, units")
TI(fx_sparks_carrier_hit, 0, 32,
   "sparks when a shot hits the carrier, count")
TF(carrier_flash_time, 0.0f, 0.4f,
   "seconds the carrier flashes when hit")
TF(carrier_hit_glow_reduced, 0.0f, 7.6f,
   "reduce flashing: carrier brightness while flashing, x")
TF(carrier_hit_glow, 0.0f, 12.0f,
   "carrier brightness while flashing from a hit, x")
TF(carrier_glow_base, 0.0f, 5.6f,
   "carrier brightness at the middle of its pulse, x")
TF(carrier_glow_pulse, 0.0f, 0.6f,
   "how much the carrier brightness pulses up and down, x")
TF(carrier_light_speed, 0.0f, 32.0f,
   "how fast the running lights chase along the hull, radians per second")
TF(carrier_light_brightness, 0.0f, 6.4f,
   "brightness of the running lights, x")
TF(carrier_bay_pulse_base, 0.0f, 2.0f,
   "cargo bay brightness at the middle of its pulse, x")
TF(carrier_bay_pulse_amp, 0.0f, 2.0f,
   "how much the cargo bay brightness pulses up and down, x")

TF(carrier_pulse_speed, 0.0f, 24.0f,
   "how fast the carrier lights pulse")

TSECTION("Wave generator")
TF(wave_mod_fast_speed, 1.0f, 5.4f,
   "FAST waves: formation speed multiplier")
TF(wave_mod_fast_dive, 1.0f, 4.6f,
   "FAST waves: dive speed multiplier")
TF(wave_low_orbit_row_drop, 0.0f, 120.0f,
   "LOW ORBIT waves: start lower by two of these row drops (units)")
TF(wave_mod_dive_storm_rate, 1.0f, 8.0f,
   "DIVE STORM waves: dive rate multiplier")
TI(wave_mod_dive_storm_divers, 0, 8,
   "DIVE STORM waves: extra divers allowed at once")
TI(wavegen_cost_hex, 1, 20,
   "budget cost of one Hex (a Ray costs 1)")
TI(wavegen_cost_shard, 1, 20,
   "budget cost of one Shard (a Ray costs 1)")
TI(wavegen_cost_diver, 1, 20,
   "budget cost of one Diver (a Ray costs 1)")
TI(wavegen_cost_splitter, 1, 20,
   "budget cost of one Splitter (a Ray costs 1)")
TI(wavegen_cost_gunner, 1, 20,
   "budget cost of one Gunner (a Ray costs 1)")
TI(wavegen_cost_shielded, 1, 20,
   "budget cost of one Shielded (a Ray costs 1)")
TI(wavegen_cost_escort, 1, 20,
   "budget cost of one Escort (a Ray costs 1)")
TI(wavegen_cost_kamikaze, 1, 20,
   "budget cost of one Kamikaze (a Ray costs 1)")
TI(wavegen_cost_teleporter, 1, 20,
   "budget cost of one Teleporter (a Ray costs 1)")
TI(wavegen_unlock_diver, 1, 8,
   "first wave on which a Diver can appear")
TI(wavegen_unlock_shielded, 1, 12,
   "first wave on which a Shielded can appear")
TI(wavegen_unlock_splitter, 1, 20,
   "first wave on which a Splitter can appear")
TI(wavegen_unlock_gunner, 1, 24,
   "first wave on which a Gunner can appear")
TI(wavegen_unlock_escort, 1, 28,
   "first wave on which a Escort can appear")
TI(wavegen_unlock_teleporter, 1, 36,
   "first wave on which a Teleporter can appear")
TI(wavegen_unlock_kamikaze, 1, 40,
   "first wave on which a Kamikaze can appear")
TI(wavegen_unlock_elite, 1, 44,
   "first wave on which a Elite can appear")
TF(wavegen_boss_variant_chance, 0.0f, 1.0f,
   "chance that a repeat boss (after each type has debuted) comes as a variant")
TI(wavegen_sector_waves, 1, 8,
   "waves per sector: the wall layout changes this often")
TF(wavegen_budget_max, 0.0f, 15.2f,
   "most average cost per enemy (before difficulty)")
TF(wavegen_sparse_bonus, 0.0f, 3.2f,
   "extra cost per enemy for shapes with holes, x the empty fraction of the grid")
TI(wavegen_mixed_from, 0, 12,
   "formation-wave index from which rows can mix two types (0 = wave 1)")
TI(wavegen_mixed_min_cells, 0, 14,
   "fewest enemies in a row for it to get a second type")
TF(wavegen_mixed_chance, 0.0f, 1.0f,
   "chance that a row gets a second type")
TI(wavegen_row_move_from, 1, 12,
   "first wave on which rows can slide or weave")
TF(wavegen_fast_row_speed, 0.0f, 6.0f,
   "speed of the fast sliding row in the MIXED pattern, x the march speed")
TI(wavegen_mod_from, 1, 12,
   "first wave that can have a modifier")
TI(wavegen_second_mod_from, 0, 24,
   "formation-wave index from which a second modifier can come")
TF(wavegen_second_mod_chance, 0.0f, 1.0f,
   "chance of a second modifier (x difficulty)")
TI(wavegen_two_elites_from, 0, 48,
   "formation-wave index from which two Elites can come")
TF(wavegen_two_elites_chance, 0.0f, 1.0f,
   "chance of a second Elite")
TF(wavegen_event_chance_max, 0.0f, 1.0f,
   "highest chance of a wave event")
TI(wavegen_grid_w_start, 1, 14,
   "columns of the formation grid on the first formation wave")
TI(wavegen_grid_w_every, 1, 8,
   "formation waves per extra grid column")
TI(wavegen_grid_h_start, 1, 7,
   "rows of the formation grid on the first formation wave")
TI(wavegen_grid_h_every, 1, 16,
   "formation waves per extra grid row")
TF(wavegen_spread_max, 0.0f, 1.2f,
   "most extra formation spacing, as a fraction (0.3 = 1.3x)")
TF(wavegen_spread_step, 0.0f, 0.14f,
   "extra formation spacing per formation wave, as a fraction")
TI(wavegen_spread_from, 0, 12,
   "formation-wave index after which the spacing starts to grow (0 = wave 1)")
TF(wavegen_budget_start, 0.0f, 5.2f,
   "average budget cost per enemy on the first formation wave")
TF(wavegen_budget_step, 0.0f, 1.2f,
   "extra average cost per enemy per formation wave")
TF(wavegen_row_move_chance, 0.0f, 1.0f,
   "chance of moving rows when they first become possible")
TF(wavegen_row_move_chance_step, 0.0f, 0.24f,
   "extra chance of moving rows per formation wave")
TF(wavegen_row_move_chance_max, 0.0f, 1.0f,
   "highest chance of moving rows")
TF(wavegen_mod_chance, 0.0f, 1.0f,
   "chance of a modifier when they first become possible (x difficulty)")
TF(wavegen_mod_chance_step, 0.0f, 0.16f,
   "extra modifier chance per formation wave")
TF(wavegen_mod_chance_max, 0.0f, 1.0f,
   "highest modifier chance (before difficulty)")
TF(wavegen_elite_chance, 0.0f, 1.0f,
   "chance of an Elite on the wave after they are introduced")
TF(wavegen_elite_chance_step, 0.0f, 0.12f,
   "extra Elite chance per wave")
TF(wavegen_elite_chance_max, 0.0f, 1.0f,
   "highest chance of an Elite")
TF(wavegen_event_chance, 0.0f, 1.0f,
   "chance of a wave event when they first become possible")
TF(wavegen_event_chance_step, 0.0f, 0.08f,
   "extra wave-event chance per wave")

TI(wavegen_event_from, 0, 52,
   "Endless: first wave that may have a wave event")
TI(wavegen_shift_from, 0, 48,
   "Endless: first wave that may get SHIFTING COVER")
TI(wavegen_shift_always, 0, 96,
   "Endless: from this wave, every wave with walls has SHIFTING COVER")

TSECTION("Demo bot")
TF(bot_eager_min, 0.0f, 2.8f,
   "least eagerness to chase shots a demo bot can roll (x shot value)")
TF(bot_threat_past, -0.2f, 0.0f,
   "a threat this many seconds overdue (negative) still counts")
TF(bot_threat_soften, 0.0f, 0.6f,
   "seconds added to arrival time when weighing danger (caps how bad an imminent threat is)")
TF(bot_arrival_slack, 0.0f, 80.0f,
   "something this far below a height still counts as reaching it, units")
TF(bot_bullet_half, 0.0f, 24.0f,
   "half width it gives an enemy shot, units")
TF(bot_bomb_half, 0.0f, 48.0f,
   "half width it gives a bomb, units")
TF(bot_missile_half, 0.0f, 56.0f,
   "half width it gives a missile, units")
TF(bot_mine_blast_half, 0.0f, 440.0f,
   "half width of danger around a lit mine, units")
TF(bot_mine_half, 0.0f, 96.0f,
   "half width it gives a falling mine, units")
TF(bot_enemy_half, 0.0f, 120.0f,
   "half width it gives a diving or falling enemy, units")
TF(bot_meteor_margin, 0.0f, 40.0f,
   "extra half width it gives a meteor beyond its radius, units")
TF(bot_flare_danger, 0.0f, 6.0f,
   "danger of open sky while a solar flare is coming")
TF(bot_beam_time, 0.0f, 0.8f,
   "seconds away it treats a boss beam as (sooner = more dangerous)")
TF(bot_aim_margin, 0.0f, 24.0f,
   "how far inside a target edge a shot must land to count as a hit, units")
TF(bot_meteor_aim_pad, 0.0f, 24.0f,
   "extra half width added to a meteor when aiming, units")
TF(bot_flyer_value, 0.0f, 2.0f,
   "extra shot value for an enemy out of the formation")
TF(bot_meteor_value, 0.0f, 6.4f,
   "shot value of a meteor")
TF(bot_carrier_half, 0.0f, 280.0f,
   "half width it aims at on a carrier, units")
TF(bot_carrier_value, 0.0f, 8.0f,
   "shot value of a carrier")
TF(bot_boss_core_half, 0.0f, 200.0f,
   "half width it aims at on a boss core, units")
TF(bot_boss_core_value, 0.0f, 10.0f,
   "shot value of a boss core")
TF(bot_boss_body_share, 0.0f, 1.0f,
   "part of the boss sprite width it aims at for a body shot, half width x sprite width")
TF(bot_boss_body_value, 0.0f, 4.8f,
   "shot value of a boss body hit")
TF(bot_capsule_min_y, 0.0f, 1080.0f,
   "a capsule lower than this y is worth catching, units")
TF(bot_capsule_reach, 0.0f, 2000.0f,
   "how far sideways it goes for a capsule, units")
TF(bot_danger_weight, 0.0f, 1600.0f,
   "cost per unit of danger when choosing a spot")
TF(bot_shot_weight, 0.0f, 480.0f,
   "reward per unit of shot value when choosing a spot")
TF(bot_distance_weight, 0.0f, 0.48f,
   "cost per unit of distance from the ship when choosing a spot")
TF(bot_gut_noise, 0.0f, 100.0f,
   "most random noise added to a spot cost (so it is not perfect)")
TF(bot_capsule_weight, 0.0f, 0.6f,
   "cost per unit of distance from a capsule")
TF(bot_drone_lane_cost, 0.0f, 120.0f,
   "cost of a drone lane blocked by a wall")
TF(bot_drone_lane_offset, 0.0f, 312.0f,
   "where it assumes its drones fly, units either side of the ship")
TF(bot_wander_chance, 0.0f, 1.0f,
   "chance to wander when nothing is going on")
TF(bot_pick_wait_max, 0.0f, 10.0f,
   "most seconds it reads the upgrade cards")
TI(bot_pick_moves_max, 1, 12,
   "upgrade cards it may look at, upper bound (exclusive)")
TI(bot_pick_move_ticks, 1, 80,
   "ticks between looking at the next upgrade card")
TI(bot_startle_min, 0, 12,
   "only re-thinks early on danger if the next think is more than this many ticks away")
TF(bot_deadzone, 0.0f, 20.0f,
   "it stops moving when this close to its goal, units")
TF(bot_move_ramp, 1.0f, 280.0f,
   "distance at which it moves at full speed (slower when closer), units")
TF(bot_miss_chance, 0.0f, 1.0f,
   "chance it misses the moment to fire")
TF(bot_use_danger, 0.0f, 16.0f,
   "danger at which it uses a stored power-up")
TF(bot_show_off_chance, 0.0f, 0.02f,
   "chance per tick to use a power-up when storage is full")
TI(bot_use_cooldown, 0, 16,
   "seconds between two power-up uses")
TF(bot_eager_max, 0.0f, 5.2f,
   "most eagerness to chase shots a demo bot can roll (x shot value)")
TF(bot_lane_half, 0.0f, 32.0f,
   "half width of a shot lane it keeps clear of walls (shot half width + margin), units")
TI(bot_think_min, 1, 60,
   "fewest ticks before it re-thinks")
TI(bot_think_max, 1, 64,
   "ticks before it re-thinks, upper bound (exclusive)")
TI(bot_react_min, 1, 4,
   "fewest ticks before it reacts to sudden danger")
TI(bot_react_max, 1, 16,
   "ticks before it reacts to sudden danger, upper bound (exclusive)")

TF(bot_prism_beam_half, 0.0f, 240.0f,
   "half width of the Prism sweeping beam the bot fears, units")
TF(bot_wander_range, 0.0f, 800.0f,
   "how far the bot may wander either side when idle, units")
TF(bot_aim_wobble, 0.0f, 24.0f,
   "random aim error either side of the goal, units")
TF(bot_pick_wait_min, 0.0f, 5.0f,
   "shortest time the bot reads the upgrade cards, seconds")

TF(bot_look_ahead, 0.0f, 4.0f,
   "seconds of danger the demo bot considers")
TF(bot_step, 0.0f, 120.0f,
   "spacing of the spots the demo bot compares")
TF(bot_panic, 0.0f, 10.0f,
   "danger where the bot stands that makes it re-think at once")

TSECTION("Difficulty levels")
TFA(difficulty_enemy_speed, 4, 0.0f, 4.9f,
    "formation speed multiplier", "easy normal hard insane")
TFA(difficulty_enemy_fire_rate, 4, 0.0f, 5.2f,
    "how often enemies shoot (2 = twice as often)", "easy normal hard insane")
TFA(difficulty_enemy_bullet_speed, 4, 0.0f, 4.6f,
    "enemy bullet speed multiplier", "easy normal hard insane")
TIA(difficulty_extra_enemy_bullets, 4, -4, 8,
    "added to the cap on enemy bullets on screen", "easy normal hard insane")
TFA(difficulty_blast_radius, 4, 0.0f, 370.0f,
    "how far a ground blast (Splitling, bomb) reaches", "easy normal hard insane")
TIA(difficulty_diver_bombs, 4, 0, 12,
    "bombs a Diver may drop on each dive", "easy normal hard insane")
TIA(difficulty_barrier_hp, 4, 0, 12,
    "hits a fresh wall cell can take (before the wall tier's bonus)", "easy normal hard insane")
TFA(difficulty_boss_hp, 4, 0.0f, 6.0f,
    "boss health multiplier (core and turrets)", "easy normal hard insane")
TFA(difficulty_wavegen_budget, 4, 0.0f, 5.2f,
    "generated waves: how much the budget buys (more = tougher enemy mix)", "easy normal hard insane")
TFA(difficulty_drop_rate, 4, 0.0f, 5.2f,
    "x the chance that a destroyed enemy drops a power-up (M9)", "easy normal hard insane")

TSECTION("Walls: tiers and layouts")
TIA(wall_tier_first_wave, 4, 0, 72,
    "the automatic tier from this wave on", "grid reinforced phase aegis")
TIA(wall_tier_walls, 4, 0, 20,
    "how many walls (<= BARRIER_MAX_WALLS)", "grid reinforced phase aegis")
TIA(wall_tier_hp_bonus, 4, 0, 8,
    "added to every cell's hit points", "grid reinforced phase aegis")
TFA(wall_tier_blast_scale, 4, 0.0f, 4.0f,
    "x the radius of chunks blown out (bombs, meteors...)", "grid reinforced phase aegis")
TFA(wall_tier_march_scale, 4, 0.0f, 4.0f,
    "x the box marching invaders erase (smaller = holds up better)", "grid reinforced phase aegis")
TIA(wall_layout_walls, 4, 0, 24,
    "0 = the tier's own count and shapes", "standard outposts bulwark citadel")
TFA(wall_layout_blast_scale, 4, 0.0f, 4.0f,
    "x the tier's blast_scale", "standard outposts bulwark citadel")
TIA(wall_layout_hp_bonus, 4, 0, 5,
    "added on top of the tier's", "standard outposts bulwark citadel")
TFA(wall_layout_regen_time, 4, 0.0f, 10.0f,
    "seconds between regrown cells, per wall (0 = none)", "standard outposts bulwark citadel")

TSECTION("Ships")
TFA(ship_speed, 3, 0.0f, 5.2f,
    "x the ship's speed", "vanguard strider juggernaut")
TFA(ship_cooldown, 3, 0.0f, 4.0f,
    "x every weapon's cooldown (below 1 fires faster)", "vanguard strider juggernaut")
TIA(ship_lives_delta, 3, -4, 4,
    "+ the difficulty's starting lives (never below 1)", "vanguard strider juggernaut")

TSECTION("Upgrades")
TIA(upgrade_max_rank, 10, 0, 12,
    "how many times each upgrade can be taken", "speed cooldown extra_shot duration magnet walls storage lucky shield_start medals")

TSECTION("Bosses: variants")
TFA(boss_variant_core_hp_scale, 5, 0.0f, 4.0f,
    "x the core's health (bosses with parts)", "standard fortified brood lancer gunship")
TFA(boss_variant_core_hp_scale_solo, 5, 0.0f, 5.2f,
    "x the core's health (bosses with no parts)", "standard fortified brood lancer gunship")
TFA(boss_variant_part_hp_scale, 5, 0.0f, 8.0f,
    "x each part's health", "standard fortified brood lancer gunship")
TFA(boss_variant_attack_scale, 5, 0.0f, 4.6f,
    "x the time between attacks (smaller = more often)", "standard fortified brood lancer gunship")
TIA(boss_variant_extra_shots, 5, 0, 8,
    "more shots per fan (rings: x3, spirals: +1 arm, missiles: +1)", "standard fortified brood lancer gunship")
TFA(boss_variant_splitling_interval, 5, 0.0f, 18.0f,
    "seconds between Splitling releases (0 = only the Warden's own)", "standard fortified brood lancer gunship")
TIA(boss_variant_special_phase, 5, 0, 12,
    "first phase with the type's special weapon", "standard fortified brood lancer gunship")
TFA(boss_variant_special_cooldown, 5, 0.0f, 4.0f,
    "x the special weapon's cooldown", "standard fortified brood lancer gunship")
