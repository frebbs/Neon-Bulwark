/* =============================================================================
 * game/tuning_list.h: the NAME, RANGE and MEANING of every gameplay number (M15)
 *
 * The game's "config manager". The VALUES live in data/tuning.cfg: that file
 * is the one place to change them, for every build. At build time
 * tools/bake_tuning.py reads it and writes <build>/generated/tuning_values.h,
 * which is compiled into the game, so a Release build plays exactly what
 * the file says (and players can't change it afterwards). Debug builds can
 * also re-read the file while playing: F7.
 *
 * Each line here is one number:
 *     TF(name, min, max, "what it means")   a float (a decimal number)
 *     TI(name, min, max, "what it means")   an int  (a whole number)
 *     TFA(name, count, min, max, "what it means", "names of the columns")
 *     TIA(...)                               the same, ONE VALUE PER TYPE (M16):
 *         a row of 'count' numbers, e.g. one per difficulty. In the file:
 *         difficulty_lives = 5 3 3 2   (the columns are named in the comment)
 *         The code reads tune.difficulty_lives[DIFFICULTY_HARD].
 * The code reads it as tune.name. Distances are in game units (the screen
 * is 1920 x 1080), times in seconds, speeds in units per second.
 * min and max are guard rails against typos in the file (the build stops
 * with a message), not design limits.
 *
 * Adding a number: a line here AND a "name = value" line in data/tuning.cfg
 * (the build tells you if one is missing).
 *
 * HOW IT WORKS (an "X-macro"): this file has no #pragma once on purpose. It
 * is #included several times, each time with TF and TI defined differently:
 * tuning.h turns every line into a struct field, tuning.c into a row of the
 * name/range table. One list, several uses.
 * ============================================================================= */

#ifndef TSECTION
#define TSECTION(title)
#endif
#ifndef TFA
#define TFA(name, count, lo, hi, doc, cols)
#endif
#ifndef TIA
#define TIA(name, count, lo, hi, doc, cols)
#endif

TSECTION("Game flow and scoring")
TF(wave_intro_time, 0.0f, 7.2f,
   "seconds of WAVE n / GET READY before the wave starts")
TF(player_dead_time, 0.0f, 6.5f,
   "seconds between the ship blowing up and the next ship (or game over)")
TI(wave_clear_bonus, 0, 400,
   "points for clearing a wave, times the wave number")
TF(trauma_decay, 0.0f, 6.5f,
   "how fast screen shake (trauma) fades, per second")
TI(hitstop_wave_clear, 0, 24,
   "ticks frozen when a wave is cleared (6/60 s)")
TI(bonus_hit_points, 0, 400,
   "bonus stage: points per enemy hit (no combo)")
TI(bonus_group_points, 0, 4000,
   "bonus stage: points for a whole flight")
TI(bonus_perfect_points, 0, 40000,
   "bonus stage: points for every enemy of the stage")
TF(bonus_result_time, 0.0f, 14.0f,
   "seconds the score card shows")
TI(hitstop_player_death, 0, 32,
   "ticks frozen (8/60 s = 0.13 s)")
TF(bomb_max_fall, 0.0f, 2100.0f,
   "terminal speed, x the difficulty's bullet speed")
TI(missile_score, 0, 100,
   "points for shooting down a homing missile")
TI(mine_score, 0, 80,
   "points for shooting a mine")
TI(meteor_score, 0, 100,
   "M11: a small meteor shot down...")
TI(meteor_big_score, 0, 200,
   "points for shooting down a big meteor")

TF(wave_first_fire_delay, 0.0f, 4.0f,
   "seconds after the fly-in before the first enemy shot")

TF(wave_first_dive_delay, 0.0f, 12.0f,
   "seconds after the fly-in before the first dive")

TI(shot_clash_score, 0, 20,
   "points for shooting down an enemy shot")

TI(bomb_shot_score, 0, 40,
   "points for shooting down a bomb")

TI(enemy_score_ray, 0, 40,
   "points for a Ray (doubled mid-dive or while flying in)")

TI(enemy_score_hex, 0, 80,
   "points for a Hex (doubled mid-dive or while flying in)")

TI(enemy_score_shard, 0, 120,
   "points for a Shard (doubled mid-dive or while flying in)")

TI(enemy_score_diver, 0, 100,
   "points for a Diver (doubled mid-dive or while flying in)")

TI(enemy_score_shielded, 0, 160,
   "points for a Shielded (doubled mid-dive or while flying in)")

TI(enemy_score_splitter, 0, 120,
   "points for a Splitter (doubled mid-dive or while flying in)")

TI(enemy_score_splitling, 0, 60,
   "points for a Splitling (doubled mid-dive or while flying in)")

TI(enemy_score_gunner, 0, 140,
   "points for a Gunner (doubled mid-dive or while flying in)")

TI(enemy_score_drone, 0, 80,
   "points for a enemy drone (doubled mid-dive or while flying in)")

TI(enemy_score_escort, 0, 120,
   "points for a Escort (doubled mid-dive or while flying in)")

TI(enemy_score_teleporter, 0, 160,
   "points for a Teleporter (doubled mid-dive or while flying in)")

TI(enemy_score_kamikaze, 0, 140,
   "points for a Kamikaze (doubled mid-dive or while flying in)")

TI(enemy_score_elite, 0, 1200,
   "points for a Elite (doubled mid-dive or while flying in)")

TF(wave_mod_bonus, 0.0f, 2.0f,
   "extra wave-clear bonus per modifier (0.5 = +50%)")
TF(game_over_input_delay, 0.0f, 4.800000000000001f,
   "seconds FIRE is ignored on game over, so a held button doesn't skip it")
TF(game_over_score_delay, 0.0f, 4.0f,
   "seconds into game over that the top-10 tables are checked (keep below game_over_input_delay)")

TSECTION("Player, weapons and shots")
TF(player_drone_offset_x, 0.0f, 220.0f,
   "drones fly this far either side of the ship")
TF(player_drone_follow, 0.0f, 40.0f,
   "how quickly they catch up (higher = tighter)")
TF(player_drone_fire_interval, 0.0f, 2.3f,
   "seconds between two drone volleys")
TF(player_drone_shot_speed, 0.0f, 5600.0f,
   "speed of a drone's shot, units per second")
TI(player_drone_max_shots, 0, 24,
   "drone shots on screen at once")
TF(player_half_width, 0.0f, 130.0f,
   "keeps the ship fully on screen")
TF(player_y, 0.0f, 3900.0f,
   "the ship's height on screen (y of its centre)")
TF(twin_gap, 0.0f, 40.0f,
   "M11 Juggernaut: half the gap between its twin shots")
TF(player_speed, 0.0f, 3600.0f,
   "the ship's top speed, units per second")
TF(player_hit_w, 0.0f, 180.0f,
   "width of the ship's hit box")
TF(player_hit_h, 0.0f, 120.0f,
   "height of the ship's hit box")
TF(player_muzzle_y, -120.0f, 0.0f,
   "where shots leave the ship, above its centre (negative = up)")
TF(drone_time, 0.0f, 60.0f,
   "seconds the drones stay out")
TF(bullet_hit_w, 0.0f, 17.0f,
   "width of a shot's hit box")
TF(bullet_hit_h, 0.0f, 73.0f,
   "height of a shot's hit box")
TF(laser_hit_w, 0.0f, 23.0f,
   "width of the laser weapon's bolt hit box")
TF(laser_hit_h, 0.0f, 180.0f,
   "height of the laser weapon's bolt hit box")
TF(weapon_time, 0.0f, 48.0f,
   "seconds a weapon power-up lasts (refilled on every pickup)")

TF(player_drone_first_delay, 0.0f, 1.2f,
   "seconds before newly launched drones fire their first volley")

TF(player_drone_offset_y, 0.0f, 40.0f,
   "drones fly this far below the ship centre, in units")

TF(player_drone_muzzle_up, 0.0f, 64.0f,
   "drone shots start this far above the drone, in units")

TFA(weapon_shot_speed, 4, 0.0f, 10000.0f,
    "speed of each weapon's shots, units per second", "basic rapid spread laser")
TFA(weapon_basic_cooldown, 3, 0.0f, 1.1800000071525574f,
    "BASIC: seconds between shots", "level 1 2 3")
TIA(weapon_basic_max_shots, 3, 0, 12,
    "BASIC: most of its shots on screen at once", "level 1 2 3")
TIA(weapon_basic_shots, 3, 0, 5,
    "BASIC: shots per trigger (a fan for SPREAD)", "level 1 2 3")
TFA(weapon_basic_fan_degrees, 3, 0.0f, 1.0f,
    "BASIC: degrees between the shots of a fan", "level 1 2 3")
TIA(weapon_basic_pierce, 3, 0, 4,
    "BASIC: enemies one shot goes through (LASER)", "level 1 2 3")
TFA(weapon_rapid_cooldown, 3, 0.0f, 1.1299999952316284f,
    "RAPID: seconds between shots", "level 1 2 3")
TIA(weapon_rapid_max_shots, 3, 0, 40,
    "RAPID: most of its shots on screen at once", "level 1 2 3")
TIA(weapon_rapid_shots, 3, 0, 5,
    "RAPID: shots per trigger (a fan for SPREAD)", "level 1 2 3")
TFA(weapon_rapid_fan_degrees, 3, 0.0f, 1.0f,
    "RAPID: degrees between the shots of a fan", "level 1 2 3")
TIA(weapon_rapid_pierce, 3, 0, 4,
    "RAPID: enemies one shot goes through (LASER)", "level 1 2 3")
TFA(weapon_spread_cooldown, 3, 0.0f, 1.2000000029802322f,
    "SPREAD: seconds between shots", "level 1 2 3")
TIA(weapon_spread_max_shots, 3, 0, 60,
    "SPREAD: most of its shots on screen at once", "level 1 2 3")
TIA(weapon_spread_shots, 3, 0, 20,
    "SPREAD: shots per trigger (a fan for SPREAD)", "level 1 2 3")
TFA(weapon_spread_fan_degrees, 3, 0.0f, 44.0f,
    "SPREAD: degrees between the shots of a fan", "level 1 2 3")
TIA(weapon_spread_pierce, 3, 0, 4,
    "SPREAD: enemies one shot goes through (LASER)", "level 1 2 3")
TFA(weapon_laser_cooldown, 3, 0.0f, 1.239999994635582f,
    "LASER: seconds between shots", "level 1 2 3")
TIA(weapon_laser_max_shots, 3, 0, 12,
    "LASER: most of its shots on screen at once", "level 1 2 3")
TIA(weapon_laser_shots, 3, 0, 5,
    "LASER: shots per trigger (a fan for SPREAD)", "level 1 2 3")
TFA(weapon_laser_fan_degrees, 3, 0.0f, 1.0f,
    "LASER: degrees between the shots of a fan", "level 1 2 3")
TIA(weapon_laser_pierce, 3, 0, 32,
    "LASER: enemies one shot goes through (LASER)", "level 1 2 3")

TI(fx_sparks_clash_orange, 0, 32,
   "orange sparks where two shots meet, count")
TI(fx_sparks_clash_cyan, 0, 24,
   "cyan sparks where two shots meet, count")
TI(fx_sparks_bomb_shot, 0, 48,
   "sparks when a shot destroys a bomb, count")
TI(fx_sparks_missile_shot, 0, 48,
   "sparks when a shot destroys a missile, count")
TF(fx_shield_hit_y, 0.0f, 80.0f,
   "enemy shield hit sparks appear this far below the enemy, units")
TI(fx_sparks_shield_hit, 0, 32,
   "sparks when a shot hits an enemy shield, count")
TF(bullet_offscreen_margin, 0.0f, 256.0f,
   "a shot this far past the screen edge is removed, units")
TF(bullet_drone_brightness, 0.0f, 3.2f,
   "brightness of a drone shot next to a normal shot, x")
TF(player_bank_ease, 0.0f, 40.0f,
   "how fast the ship leans into a turn, per second")
TF(player_drone_blink_rate, 0.0f, 32.0f,
   "drone blink steps per second in their last seconds")
TF(player_drone_blink_rate_reduced, 0.0f, 16.0f,
   "reduce flashing: drone blink steps per second in their last seconds")
TF(player_drone_blink_time, 0.0f, 12.0f,
   "seconds before the drones run out when they start to blink")
TF(player_drone_bob, 0.0f, 16.0f,
   "how far the drones bob up and down, units")
TF(player_drone_bob_rate, 0.0f, 20.0f,
   "drone bob speed, radians per second")
TF(player_exhaust_warp_thrust, 1.0f, 92.0f,
   "thrust above cruise at which the exhaust reaches full warp length, x")
TF(player_exhaust_length, 0.0f, 104.0f,
   "exhaust plume length while cruising, units")
TF(player_exhaust_flicker, 0.0f, 40.0f,
   "how much the exhaust plume length flickers, units")
TF(player_exhaust_flicker_rate, 0.0f, 124.0f,
   "exhaust plume flicker speed, radians per second")
TF(player_exhaust_warp_length, 0.0f, 640.0f,
   "extra exhaust plume length at full warp, units")
TF(player_exhaust_y, 0.0f, 120.0f,
   "the exhaust nozzle sits this far below the ship centre, units")
TF(player_exhaust_core, 0.0f, 64.0f,
   "size of the hot exhaust core, units")
TF(player_exhaust_core_pulse, 0.0f, 12.0f,
   "how much the hot exhaust core pulses, units")
TF(player_exhaust_core_rate, 0.0f, 188.0f,
   "hot exhaust core pulse speed, radians per second")
TF(player_invuln_blink_rate, 0.0f, 40.0f,
   "ship blink steps per second while invulnerable")
TF(player_invuln_blink_rate_reduced, 0.0f, 16.0f,
   "reduce flashing: ship blink steps per second while invulnerable")
TF(player_flame_length, 0.0f, 56.0f,
   "engine flame length beyond the hull, units")
TF(player_flame_flicker, 0.0f, 24.0f,
   "how much the engine flame length flickers, units")
TF(player_flame_flicker_rate, 0.0f, 160.0f,
   "engine flame flicker speed, radians per second")
TF(player_bank_squash, 0.0f, 1.0f,
   "how much narrower the ship looks at full bank, fraction")
TF(player_bank_yaw, 0.0f, 0.48f,
   "how far the ship turns towards the turn at full bank, radians")

TSECTION("Formation")
TF(formation_cell_h, 0.0f, 230.0f,
   "vertical spacing between rows")
TF(formation_drop_distance, 0.0f, 110.0f,
   "how far they descend at each edge")
TF(formation_weave_speed, 0.0f, 9.7f,
   "how fast a weaving row ripples, radians per second")
TF(formation_weave_step, 0.0f, 2.8f,
   "phase difference between neighbours: the ripple")
TF(formation_drop_speed, 0.0f, 1100.0f,
   "units per second while descending")
TF(splitling_speed_x, 0.0f, 680.0f,
   "sideways speed of a Splitter's two children")
TF(splitling_speed_y, 0.0f, 760.0f,
   "downward speed of a Splitter's two children")
TF(formation_cell_w, 0.0f, 310.0f,
   "horizontal spacing between enemies")
TF(formation_screen_margin, 0.0f, 160.0f,
   "how close to the screen edge they come")
TF(enemy_drone_fall, 0.0f, 500.0f,
   "how fast a boss drone sinks, units per second")
TF(teleport_warn, 0.0f, 2.8f,
   "seconds of shimmer (and a ghost at the new slot) before a jump")
TF(teleport_min, 0.0f, 12.0f,
   "seconds between jumps: at least...")
TF(teleport_max, 0.0f, 24.0f,
   "seconds between two Teleporter jumps at most")
TF(elite_size, 0.0f, 6.9f,
   "an Elite is this much bigger than a normal enemy")
TF(enemy_hit_w, 0.0f, 170.0f,
   "width of an enemy's hit box (Elites are bigger)")
TF(enemy_hit_h, 0.0f, 130.0f,
   "height of an enemy's hit box")

TF(formation_top_y, 0.0f, 680.0f,
   "y of the top row of the formation when a wave starts")

TF(formation_fit_slack, 0.0f, 160.0f,
   "extra room kept free when wide spacing is squeezed to fit the screen, units")

TF(formation_extra_rows_max, 0.0f, 8.0f,
   "rows of extra starting descent at full pressure (later waves start lower)")

TF(formation_extra_row_drop, 0.0f, 120.0f,
   "units lower per extra row of starting descent")

TF(formation_base_speed, 0.0f, 280.0f,
   "march speed on wave 1, units per second")

TF(formation_pressure_speed, 0.0f, 400.0f,
   "extra march speed at full pressure, units per second")

TF(formation_speedup, 0.0f, 7.2f,
   "extra march speed when nearly all are killed, x the base speed")

TF(splitling_spawn_offset, 0.0f, 56.0f,
   "how far each Splitling starts from the Splitter, x WORLD_SCALE units")

TF(splitling_hit_w, 0.0f, 136.0f,
   "width of a Splitling hit box, x WORLD_SCALE units")

TF(splitling_hit_h, 0.0f, 112.0f,
   "height of a Splitling hit box, x WORLD_SCALE units")

TF(enemy_drone_hit_w, 0.0f, 160.0f,
   "width of an enemy drone hit box, x WORLD_SCALE units")

TF(enemy_drone_hit_h, 0.0f, 120.0f,
   "height of an enemy drone hit box, x WORLD_SCALE units")

TI(enemy_shielded_hp, 1, 12,
   "hits a Shielded enemy takes")

TI(enemy_elite_hp, 1, 40,
   "hits an Elite takes")

TF(elite_first_burst, 0.0f, 8.0f,
   "seconds after the wave starts before an Elite fires its first burst")

TF(elite_first_burst_step, 0.0f, 1.4f,
   "extra seconds before the first burst per column, so Elites do not fire together")

TF(wave_spread_max, 0.0f, 5.4f,
   "the widest formation spacing a wave may ask for")

TSECTION("Fly-in entrances and bonus flights")
TF(entry_speed, 0.0f, 4400.0f,
   "average speed along the curve, units per second (normal enemy speed)")
TF(entry_time_min, 0.0f, 3.6f,
   "...but no curve is quicker than this...")
TF(entry_time_max, 0.0f, 12.0f,
   "...or slower than this, in seconds")
TF(entry_group_gap, 0.0f, 1.3f,
   "between one group (a row, or a pair of rows) setting off and the next")
TF(entry_step, 0.0f, 1.1f,
   "between neighbours in the same group: they fly in a line")
TF(entry_lowest, 0.0f, 2800.0f,
   "the lowest any control point (so any curve) goes")
TF(entry_wait_y, -2400.0f, 0.0f,
   "where an enemy waits for its turn: high above the screen, out of reach")
TF(bonus_start, 0.0f, 8.9f,
   "seconds before the first flight (the 'BONUS STAGE' banner)")
TF(bonus_group_gap, 0.0f, 8.4f,
   "between one flight setting off and the next")
TF(bonus_step, 0.0f, 1.2f,
   "between neighbours in a flight")

TF(bonus_flight_speedup, 0.0f, 0.8f,
   "seconds less per curve on each later bonus stage")

TI(bonus_flyer_hp, 1, 4,
   "hits a bonus-stage flyer takes")

TF(entry_sides_start_y, 0.0f, 1040.0f,
   "start height of a side entrance (ENTRY_SIDES), units")

TF(entry_sides_pair_step, 0.0f, 160.0f,
   "each later pair of rows starts this much lower (ENTRY_SIDES), units")

TF(entry_sides_dip_x, 0.0f, 1.0f,
   "how far past the centre the dip goes, x screen width (ENTRY_SIDES)")

TF(entry_sides_rise, 0.0f, 1200.0f,
   "the last pull point lies this far below the slot (ENTRY_SIDES), units")

TF(entry_loop_start_y, 0.0f, 400.0f,
   "start height of a looping entrance (ENTRY_LOOP), units")

TF(entry_loop_swing, 0.0f, 1.4f,
   "how far to the far side the loop swings, x screen width (ENTRY_LOOP)")

TF(entry_loop_back, 0.0f, 1.6f,
   "how far back to its own side the loop comes, x screen width (ENTRY_LOOP)")

TF(entry_loop_back_y, 0.0f, 2560.0f,
   "height of the loop second pull point (ENTRY_LOOP), units")

TF(entry_cross_start_y, 0.0f, 800.0f,
   "start height of a crossing entrance (ENTRY_CROSS), units")

TF(entry_cross_row_step, 0.0f, 100.0f,
   "each later row starts this much lower (ENTRY_CROSS), units")

TF(entry_cross_mid_y, 0.0f, 2640.0f,
   "height where both streams cross in the middle (ENTRY_CROSS), units")

TF(entry_cross_rise, 0.0f, 1040.0f,
   "the last pull point lies this far below the slot (ENTRY_CROSS), units")

TF(entry_top_col_spacing, 0.0f, 5.2f,
   "columns counted per step of delay from the middle, x cell width (ENTRY_TOP)")

TF(entry_top_sway, 0.0f, 560.0f,
   "sideways sway of a from-above entrance (ENTRY_TOP), units")

TF(entry_top_row_gap, 0.0f, 0.64f,
   "seconds between rows setting off (ENTRY_TOP, bottom row first)")

TF(entry_top_sway_pull, 0.0f, 6.0f,
   "first pull point sways this much more, x sway (ENTRY_TOP)")

TF(entry_top_start_y, -320.0f, 0.0f,
   "start height above the screen of a from-above entrance (ENTRY_TOP), units")

TF(entry_top_drop_in, 0.0f, 320.0f,
   "second pull point lies this far above the slot (ENTRY_TOP), units")

TF(entry_length_factor, 0.0f, 3.2f,
   "curve length estimate, x the length of the line through its points")

TF(bonus_flight_time, 0.0f, 14.4f,
   "seconds a bonus flight takes along its curve on the first bonus stage (and the longest)")

TF(bonus_flight_time_min, 0.0f, 9.6f,
   "seconds a bonus flight takes at least (the fastest)")

TF(entry_side_offscreen, 0.0f, 240.0f,
   "how far off the screen side a side entrance starts, units")

TSECTION("Dives, escorts, Kamikazes, Teleporters, drones")
TF(dive_gravity, 0.0f, 3600.0f,
   "downward acceleration, units/s^2")
TF(dive_max_fall, 0.0f, 2300.0f,
   "a diver's fastest downward speed, units per second")
TF(dive_steer, 0.0f, 16.0f,
   "how hard it turns towards target_x")
TF(dive_max_side, 0.0f, 1500.0f,
   "a diver's fastest sideways speed, units per second")
TF(dive_return_speed, 0.0f, 2100.0f,
   "speed of an enemy flying back to its slot, units per second")
TF(enemy_drone_steer, 0.0f, 10.0f,
   "how hard it turns towards its target x")
TF(enemy_drone_max_side, 0.0f, 960.0f,
   "fastest sideways speed of a boss drone")
TF(escort_catch_up, 0.0f, 3600.0f,
   "how fast an Escort flies to its place beside its leader")
TF(escort_side, 0.0f, 200.0f,
   "how far beside the leader it flies...")
TF(escort_back, 0.0f, 73.0f,
   "...and how far behind (above) it")
TF(kamikaze_windup, 0.0f, 3.0f,
   "seconds it shakes in its slot before it goes")
TF(kamikaze_start, 0.0f, 1200.0f,
   "a Kamikaze's speed as it leaves its slot, units per second")
TF(kamikaze_accel, 0.0f, 6000.0f,
   "...speeding up by this much per second...")
TF(kamikaze_max, 0.0f, 3600.0f,
   "a Kamikaze's top speed, units per second")
TF(kamikaze_aim_y, 0.0f, 4000.0f,
   "it aims at the ship's x at about the ship's height")

TF(dive_rate_pressure, 0.0f, 3.2f,
   "how much more often enemies dive at full wave pressure (0.8 = 80 percent more)")

TF(dive_gap_min, 0.0f, 6.4f,
   "shortest gap between two dives, before the wave and difficulty speed-up (seconds)")

TF(dive_gap_max, 0.0f, 15.2f,
   "longest gap between two dives, before the wave and difficulty speed-up (seconds)")

TI(dive_max_divers_base, 0, 4,
   "enemies allowed to dive at once at zero wave pressure")

TF(dive_max_divers_pressure, 0.0f, 8.0f,
   "extra divers allowed at once at full wave pressure (rounded)")

TF(diver_bomb_top, 0.0f, 600.0f,
   "a Diver only bombs below this height from the top of the screen (units)")

TF(diver_bomb_inherit, 0.0f, 1.6f,
   "share of the Diver velocity a dropped bomb starts with")

TF(diver_bomb_min_fall, 0.0f, 480.0f,
   "slowest starting fall speed of a dropped bomb (units per second)")

TF(escort_shot_speed, 0.0f, 3.4f,
   "Escort shot speed, x the normal enemy shot speed")

TF(escort_shot_top, 0.0f, 800.0f,
   "an Escort only fires below this height from the top of the screen (units)")

TF(dive_offscreen_margin, 0.0f, 240.0f,
   "how far below the screen a diver goes before it flies home, units")

TF(dive_reenter_y, -240.0f, 0.0f,
   "y above the screen where a diver reappears to fly home")

TF(enemy_drone_weave_phase, 0.0f, 0.04f,
   "weave phase change per unit of height, radians per unit")

TF(teleport_retry, 0.0f, 4.0f,
   "seconds before a Teleporter with nowhere to go tries again")

TF(escort_recruit_range, 0.0f, 12.8f,
   "how near an Escort must be to join a diver, in formation columns")

TI(escort_bombs, 0, 4,
   "shots an Escort fires on its way down")

TF(escort_bomb_stagger, 0.0f, 1.6f,
   "seconds between the two wingmen firing")

TF(dive_hop_x, 0.0f, 640.0f,
   "sideways speed of the peel-off hop when a dive starts, units per second")

TF(dive_hop_y, -1040.0f, 0.0f,
   "upward speed of the peel-off hop when a dive starts (negative = up), units per second")

TF(enemy_drone_weave, 0.0f, 240.0f,
   "sideways weave speed of an enemy drone, units per second")

TF(enemy_drone_weave_rate, 0.0f, 12.0f,
   "how fast an enemy drone weaves, radians per second")

TF(dive_steer_accel_max, 0.0f, 2000.0f,
   "a diver's strongest sideways steering, units per second squared")
TF(enemy_drone_turn, 0.0f, 2000.0f,
   "how fast a boss drone can change its sideways speed, units per second squared")
TF(kamikaze_shake, 0.0f, 16.0f,
   "how far a Kamikaze jitters sideways while winding up, units")
TF(kamikaze_shake_rate, 0.0f, 120.0f,
   "speed of the Kamikaze wind-up jitter, radians per second")
TF(enemy_ground_margin, 0.0f, 40.0f,
   "how far above the ground line a falling enemy counts as landed, units")

TI(fx_sparks_teleport_from, 0, 40,
   "sparks where a Teleporter vanishes, count")
TI(fx_sparks_teleport_to, 0, 56,
   "sparks where a Teleporter reappears, count")
TI(fx_sparks_drone_ground, 0, 32,
   "sparks when a drone fizzles out at the ground, count")

TSECTION("Enemy fire and bombs")
TF(diver_bomb_range_x, 0.0f, 640.0f,
   "how far to the side of the player it may drop")
TF(diver_bomb_min_height, 0.0f, 1100.0f,
   "minimum height above the player when dropped")
TF(diver_bomb_gap, 0.0f, 1.4f,
   "seconds between two bombs from the same Diver")
TF(elite_burst_min, 0.0f, 11.0f,
   "an Elite fires its 3-shot fan every this many seconds at least...")
TF(elite_burst_max, 0.0f, 16.0f,
   "seconds between two Elite bursts at most")

TF(enemy_shot_speed_base, 0.0f, 2080.0f,
   "enemy shot speed at zero wave pressure (units per second, x difficulty)")

TF(enemy_shot_speed_pressure, 0.0f, 800.0f,
   "enemy shot speed added at full wave pressure (units per second)")

TF(wave_mod_barrage_fire, 1.0f, 6.0f,
   "BARRAGE waves: enemy fire rate multiplier")

TF(enemy_fire_gap_min, 0.0f, 1.4f,
   "shortest gap between two enemy shots, before the wave and difficulty speed-up (seconds)")

TF(enemy_fire_gap_max, 0.0f, 5.2f,
   "longest gap between two enemy shots, before the wave and difficulty speed-up (seconds)")

TI(enemy_max_shots_base, 0, 8,
   "enemy shots allowed on screen at zero wave pressure")

TF(enemy_max_shots_pressure, 0.0f, 20.0f,
   "extra enemy shots allowed on screen at full wave pressure (rounded)")

TI(wave_mod_barrage_shots, 0, 8,
   "BARRAGE waves: extra enemy shots allowed on screen")

TF(gunner_aimed_chance, 0.0f, 1.0f,
   "chance a Gunner fires one aimed shot instead of a 3-shot spread")

TF(gunner_aimed_speed, 0.0f, 3.4f,
   "Gunner aimed shot speed, x the normal enemy shot speed")

TF(gunner_spread_side, 0.0f, 1.12f,
   "Gunner spread: sideways speed of the outer shots, x the shot speed")

TF(elite_shot_speed, 0.0f, 3.2f,
   "Elite shot speed, x the normal enemy shot speed")

TF(elite_fire_pressure, 0.0f, 2.0f,
   "how much more often Elites fire at full wave pressure (0.5 = 50 percent more)")

TF(elite_spread_angle, 0.0f, 0.64f,
   "angle between the shots of an Elite burst (radians)")

TF(bomb_side_drag, 0.0f, 6.0f,
   "how quickly a bomb loses its sideways drift, fraction per second")

TF(gunner_spread_down, 0.0f, 1.5f,
   "Gunner spread: downward speed of the outer shots, x the shot speed")
TF(enemy_muzzle_y, 0.0f, 80.0f,
   "how far below an enemy its shots start, units")
TF(diver_bomb_drop_y, 0.0f, 80.0f,
   "how far below a Diver its bombs start, units")
TF(escort_muzzle_y, 0.0f, 80.0f,
   "how far below an Escort its shot starts, units")
TF(elite_muzzle_y, 0.0f, 80.0f,
   "how far below an Elite its shots start, units before world scale")

TF(bomb_hit_size, 0.0f, 88.0f,
   "collision box of a bomb, design units (x world scale)")
TF(blast_grow_time, 0.0f, 1.3f,
   "seconds a ground blast ring grows (the dangerous part)")
TF(blast_fade_time, 0.0f, 1.4000000000000001f,
   "seconds a ground blast then fades (harmless)")
TF(mine_hit_size, 0.0f, 120.0f,
   "collision box of a mine, design units (x world scale)")
TF(mine_fuse, 0.0f, 2.4000000000000004f,
   "seconds from a mine lighting to going off")
TF(missile_hit_size, 0.0f, 80.0f,
   "collision box of a missile, design units (x world scale)")
TF(missile_life, 0.0f, 28.0f,
   "seconds before a missile burns out")
TF(bomb_gravity, 0.0f, 2800.0f,
   "bomb gravity, units per second per second")
TF(mine_drift, 0.0f, 220.0f,
   "a mine's slow final falling speed, units/s")
TF(missile_turn, 0.0f, 7.6000000000000005f,
   "radians per second a missile can turn")
TF(missile_commit, 0.0f, 1100.0f,
   "closer than this (in height) to its target, a missile stops steering")
TF(missile_max_slant, 0.0f, 2.8000000000000003f,
   "a missile's sideways speed is at most this x its falling speed (0.7 = 35 degrees)")

TI(fx_sparks_enemy_fire, 0, 16,
   "sparks of the muzzle puff when an enemy fires, count")
TI(fx_sparks_elite_fire, 0, 32,
   "sparks of the muzzle puff when an Elite fires its spread, count")
TI(fx_sparks_ground_blast, 0, 64,
   "sparks of a ground blast (bomb, Splitling, Kamikaze), count")
TI(fx_sparks_bomb_wall, 0, 56,
   "pink sparks when a bomb hits a wall, count")
TI(fx_sparks_bomb_wall_chips, 0, 40,
   "green wall chips when a bomb hits a wall, count")
TF(bomb_ground_offset, 0.0f, 24.0f,
   "a bomb blows up this far above the ground line, units")
TI(fx_sparks_bullet_fizzle, 0, 24,
   "sparks when an enemy shot fizzles at the ground, count")
TI(hazard_bomb_blink_ticks, 1, 48,
   "ticks per on/off step of the bomb blink")
TF(hazard_bomb_aid_brightness, 0.0f, 6.4f,
   "colour aid: brightness of a bomb in the danger colour, x")

TSECTION("Hazards and wave events")
TF(bomb_barrier_radius, 0.0f, 96.0f,
   "a bomb hitting a barrier blows out a chunk this big")
TF(missile_barrier_radius, 0.0f, 73.0f,
   "a missile hitting a wall blows out a chunk this big")
TF(mine_barrier_radius, 0.0f, 120.0f,
   "a mine going off on a wall blows out a chunk this big")
TF(mine_blast_radius, 0.0f, 300.0f,
   "radius of a mine's air blast")
TF(mine_trigger_range, 0.0f, 420.0f,
   "the ship this close lights a mine")
TF(flare_burn_chance, 0.0f, 1.0f,
   "M11: the share of enemies the solar flare burns")
TI(meteor_count, 0, 56,
   "rocks in one shower (in the header since M14, so the tests can count them)")
TF(wevent_warning_time, 0.0f, 10.0f,
   "seconds the warning banner shows before a wave event")
TF(meteor_shower_time, 0.0f, 28.0f,
   "seconds a meteor shower lasts (all rocks fall in this time)")
TF(emp_time, 0.0f, 18.0f,
   "seconds the EMP freezes the enemies")
TF(flare_sweep_time, 0.0f, 8.9f,
   "seconds the solar flare takes to sweep down the screen")
TF(flare_band, 0.0f, 560.0f,
   "how tall the band of fire is, in game units")
TF(flare_overheat, 0.0f, 12.0f,
   "seconds the ship's gun stays jammed")

TF(wevent_delay_min, 0.0f, 32.0f,
   "earliest a wave event starts after the wave begins (seconds)")

TF(wevent_delay_max, 0.0f, 56.0f,
   "latest a wave event starts after the wave begins (seconds)")

TF(meteor_hit_ship, 0.0f, 6.4f,
   "meteor hit box against the ship, x its radius (width and height)")

TF(meteor_wall_bite, 0.0f, 5.2f,
   "radius of the hole a meteor knocks in a wall, x its own radius")

TF(meteor_big_chance, 0.0f, 1.0f,
   "chance a meteor is a big one")

TF(meteor_spawn_margin, 0.0f, 480.0f,
   "meteors start at least this far from the screen sides (units)")

TF(meteor_drift_min, 0.0f, 80.0f,
   "slowest sideways drift of a meteor, towards the middle (units per second)")

TF(meteor_drift_max, 0.0f, 560.0f,
   "fastest sideways drift of a meteor, towards the middle (units per second)")

TF(meteor_fall_min, 0.0f, 1000.0f,
   "slowest meteor fall speed, x the difficulty bullet speed (units per second)")

TF(meteor_fall_max, 0.0f, 1440.0f,
   "fastest meteor fall speed, x the difficulty bullet speed (units per second)")

TF(meteor_big_radius, 0.0f, 120.0f,
   "radius of a big meteor, before WORLD_SCALE (units)")

TF(meteor_radius, 0.0f, 80.0f,
   "radius of a small meteor, before WORLD_SCALE (units)")

TI(meteor_big_hp, 1, 8,
   "hits to destroy a big meteor")

TI(meteor_hp, 1, 4,
   "hits to destroy a small meteor")

TF(meteor_spawn_jitter_min, 0.0f, 2.0f,
   "shortest gap between meteors, x the even spacing")

TF(meteor_spawn_jitter_max, 0.0f, 6.0f,
   "longest gap between meteors, x the even spacing")

TF(mine_fall_slowdown, 0.0f, 1200.0f,
   "how fast a dropped mine loses fall speed until it drifts, units per second per second")

TF(carrier_bob, 0.0f, 24.0f,
   "how far the carrier floats up and down, units")
TF(carrier_bob_rate, 0.0f, 8.0f,
   "speed of the carrier float, radians per second")

TI(fx_sparks_mine_blast, 0, 72,
   "sparks when a mine blows up, count")
TF(mine_ground_offset, 0.0f, 40.0f,
   "a mine counts as on the ground this far above the ground line, units")
TI(fx_sparks_missile_wall, 0, 48,
   "sparks when a missile hits a wall, count")
TF(missile_offscreen_margin, 0.0f, 240.0f,
   "a missile this far past the screen side is removed, units")
TI(fx_sparks_missile_fizzle, 0, 32,
   "sparks when a missile fizzles out, count")
TI(fx_sparks_emp_shield, 0, 40,
   "sparks on each enemy an EMP gives a shield, count")
TI(fx_sparks_overheat, 0, 64,
   "sparks when the flare overheats the ship, count")
TF(wave_event_ground_margin, 0.0f, 160.0f,
   "meteors and the flare sweep run this far below the ground line before they end, units")
TF(meteor_ground_offset, 0.0f, 24.0f,
   "a meteor hits the ground this far above the ground line, units")
TI(fx_sparks_meteor_ground, 0, 48,
   "sparks when a meteor hits the ground, count")
TI(fx_sparks_meteor_hit, 0, 32,
   "sparks when a shot chips a meteor, count")
TF(meteor_spawn_above, 0.0f, 240.0f,
   "meteors start this far above the screen top, units")
TI(hazard_mine_lit_blink_ticks, 1, 24,
   "ticks per on/off step of a lit mine blink")
TI(hazard_mine_idle_blink_ticks, 1, 160,
   "ticks per on/off step of an unlit mine blink")
TF(hazard_mine_aid_brightness_on, 0.0f, 7.2f,
   "colour aid: brightness of a mine on its blink, x")
TF(hazard_mine_aid_brightness_off, 0.0f, 4.4f,
   "colour aid: brightness of a mine between blinks, x")
TF(hazard_mine_spin, 0.0f, 0.08f,
   "how far a mine turns per tick, radians")
TF(hazard_missile_aid_brightness, 0.0f, 7.2f,
   "colour aid: brightness of a missile in the danger colour, x")
TF(hazard_blast_flash, 0.0f, 1.0f,
   "strength of the white flash at the start of a blast, 0..1")
TF(hazard_blast_flash_time, 0.0f, 0.48f,
   "seconds the white flash of a blast lasts")
TF(hazard_blast_flash_reduced, 0.0f, 1.0f,
   "reduce flashing: the blast flash at this part of its strength, fraction")

TSECTION("Walls")
TF(barrier_shift_amp, 0.0f, 560.0f,
   "furthest it goes either side (less if the screen edge is nearer)")
TF(barrier_shift_period, 0.0f, 36.0f,
   "seconds for one full swing there and back")
TF(barrier_shift_margin, 0.0f, 160.0f,
   "walls keep this far from the screen edges")

TF(wall_flash_time, 0.0f, 1.12f,
   "seconds a wall cell flashes when hit")

TI(fx_sparks_per_wall_block, 0, 16,
   "sparks per wall block erased by an enemy or the boss laser, count")
TI(fx_sparks_wall_hit, 0, 20,
   "sparks when a shot chips a wall block, count")
TI(fx_sparks_wall_break, 0, 48,
   "sparks when a shot breaks a wall block, count")
TI(fx_wall_chip_busy, 0, 160,
   "more broken blocks than this in one tick: one falling chip each instead of two")

TSECTION("Bosses")
TF(boss_enter_speed, 0.0f, 1400.0f,
   "flying in: in place before the 1.8 s wave intro ends (the lowest, the Stinger at 385, takes 1.6 s from y -150)")
TF(boss_patrol_speed, 0.0f, 600.0f,
   "side to side, x1 / x1.3 / x1.6 by phase")
TF(boss_track_speed, 0.0f, 1700.0f,
   "Warden phase 3: sliding over the player before a laser")
TF(boss_turret_turn_speed, 0.0f, 6.5f,
   "radians per second the Warden's barrels can swing")
TF(boss_side_margin, 0.0f, 920.0f,
   "how close the hull's centre comes to the screen edges (at least)")
TF(boss_track_time_min, 0.0f, 2.0f,
   "tracks at least this long...")
TF(boss_track_time_max, 0.0f, 8.0f,
   "...and at most this long, stopping early once over the ship")
TF(boss_laser_warning_time, 0.0f, 3.6f,
   "the warning line: long enough to get out of the way")
TF(boss_laser_firing_time, 0.0f, 2.5f,
   "how long the Warden's laser fires, seconds")
TF(boss_laser_cooldown, 0.0f, 18.0f,
   "seconds between two Warden lasers (x the variant's special cooldown)")
TF(boss_beam_sweep_time, 0.0f, 9.7f,
   "seconds the Prism's beam takes to sweep")
TF(boss_death_time, 0.0f, 8.9f,
   "seconds the boss takes to blow up")
TF(boss_death_blast_gap, 0.0f, 1.2f,
   "seconds between blasts while a boss blows up")
TF(boss_turret_barrel, 0.0f, 140.0f,
   "barrel tip, from the turret's centre (x the type's scale)")
TF(boss_beam_warning_time, 0.0f, 4.5f,
   "Prism: warning line before the sweep")
TF(boss_beam_sweep_angle, 0.0f, 3.8f,
   "Prism: it sweeps from -this to +this radians (about 55 degrees)")
TF(boss_spray_half_arc, 0.0f, 4.9f,
   "boss arc bursts and sprinklers cover -this..+this radians from straight down (about 70 degrees)")
TF(boss_beam_cooldown, 0.0f, 24.0f,
   "seconds between two Prism beam sweeps")
TF(boss_missile_speed, 0.0f, 1400.0f,
   "x the difficulty's bullet speed")
TI(boss_drones_max, 0, 32,
   "most boss drones alive at once")
TF(boss_core_hp, 0.0f, 600.0f,
   "first boss on Normal, in damage points: a core hit does BOSS_CORE_DAMAGE (4), a hull hit 3..1 (boss.c), so about 38 core hits (was 45 core-only hits before the hull counted)")
TF(boss_turret_hp, 0.0f, 40.0f,
   "hits per turret, first boss, Normal")
TI(boss_kill_score, 0, 6000,
   "points for a boss, times its tier (1 for the first boss of a game)")
TI(boss_turret_score, 0, 1000,
   "points for destroying a boss part")
TF(boss_shot_speed, 0.0f, 1800.0f,
   "x the difficulty's bullet speed")
TF(boss_bob, 0.0f, 40.0f,
   "the hover bob: +- this many units")
TF(boss_laser_width, 0.0f, 170.0f,
   "the Warden's beam: its width (and what it can hit)")
TF(boss_beam_width, 0.0f, 96.0f,
   "width of the Prism's sweeping beam")
TI(boss_core_damage, 0, 16,
   "damage a shot does to a boss's core (the hull does 3 down to 1)")

TF(boss_start_y, 0.0f, 600.0f,
   "units above the top of the screen where a boss appears before flying in")

TF(boss_first_fire_delay, 0.0f, 5.0f,
   "seconds before a new boss fires its first volley")

TF(boss_first_alt_delay, 0.0f, 10.0f,
   "seconds before a new boss uses its second weapon the first time")

TF(boss_first_splitling_delay, 0.0f, 16.0f,
   "seconds before a new boss releases its first Splitlings")

TF(boss_first_bomb_delay, 0.0f, 12.0f,
   "seconds before a new boss drops its first bomb or mine")

TF(boss_edge_pad, 0.0f, 100.0f,
   "extra units between a wide boss sprite and the screen edge")

TF(boss_phase2_health, 0.0f, 1.0f,
   "health share (0..1) below which a boss enters phase 2")

TF(boss_phase3_health, 0.0f, 1.0f,
   "health share (0..1) below which a boss enters phase 3")

TF(boss_track_lineup, 0.0f, 64.0f,
   "units between Warden and ship that count as lined up to fire the tracking laser")

TF(boss_special_first_delay, 0.0f, 10.0f,
   "seconds until the first special once its phase begins")

TF(boss_beam_cancel_cooldown, 0.0f, 10.0f,
   "seconds of special cooldown after a beam is dropped because the player died")

TF(boss_patrol_phase_boost, 0.0f, 2.0f,
   "extra patrol speed share per phase after the first")

TF(boss_bob_speed, 0.0f, 10.0f,
   "speed of the boss hover bob, in radians per second")

TF(boss_bastion_spin_special, 0.0f, 8.0f,
   "Bastion shield turn speed with its special ready, radians per second")

TF(boss_bastion_spin_phase2, 0.0f, 8.0f,
   "Bastion shield turn speed from phase 2, radians per second")

TF(boss_warden_splitling_interval, 0.5f, 30.0f,
   "seconds between Warden Splitling releases from phase 2")

TF(boss_shield_inner, 0.0f, 1.0f,
   "inner edge of the Bastion shield ring, as a share of its radius")

TF(boss_shield_outer, 1.0f, 3.0f,
   "outer edge of the Bastion shield ring, as a share of its radius")

TF(boss_arc_gap_min, 0.0f, 1.5f,
   "least angle in radians between the ship and the gap of an arc burst")

TF(boss_arc_gap_max, 0.0f, 1.5f,
   "largest angle in radians between the ship and the gap of an arc burst")

TF(boss_arc_gap_edge, 0.0f, 1.0f,
   "radians the arc gap keeps away from the edge of the spray arc")

TI(boss_warden_core_fan_max, 1, 12,
   "most shots in a Warden core fan once both turrets are gone")

TF(boss_warden_bomb_interval, 0.5f, 10.0f,
   "seconds between Warden bomb checks from phase 2")

TF(boss_warden_bomb_range, 0.0f, 560.0f,
   "units the ship may be from the Warden sideways for it to drop a bomb")

TF(boss_warden_bomb_retry, 0.0f, 2.0f,
   "seconds before the Warden checks again when the ship was not below it")

TI(boss_hive_fan_count, 1, 8,
   "shots in a Hive volley before variant extras")

TF(boss_hive_fan_spread, 0.0f, 0.8f,
   "radians between shots in a Hive volley")

TF(boss_hive_mine_interval, 0.5f, 14.0f,
   "seconds between Hive mines from phase 2")

TF(boss_hive_mine_spread, 0.0f, 240.0f,
   "units a Hive mine may land left or right of the core")

TI(boss_hive_swarm_drones, 0, 8,
   "drones in the Hive special swarm")

TI(boss_prism_ring_shots, 3, 31,
   "shots in a Prism arc burst before variant extras")

TI(boss_prism_ring_gap, 0, 6,
   "shots left out to make the gap in a Prism arc burst")

TF(boss_prism_ring_speed, 0.1f, 2.0f,
   "Prism arc shot speed as a share of boss shot speed")

TF(boss_prism_fan_interval, 0.3f, 6.0f,
   "seconds between Prism aimed fans from phase 2")

TI(boss_prism_fan_count, 1, 9,
   "shots in a Prism aimed fan before variant extras")

TF(boss_prism_fan_spread, 0.0f, 0.6f,
   "radians between shots in a Prism aimed fan")

TF(boss_helix_pause, 0.0f, 5.0f,
   "seconds the Helix sprinkler rests between bursts")

TF(boss_helix_burst, 0.2f, 10.0f,
   "seconds a Helix sprinkler burst lasts")

TF(boss_helix_turn, 0.0f, 6.0f,
   "Helix sprinkler swing speed in phase 1, radians per second")

TF(boss_helix_shot_interval, 0.05f, 1.0f,
   "seconds between Helix sprinkler shots")

TI(boss_helix_arms, 1, 6,
   "Helix sprinkler arms in phase 1")

TF(boss_helix_shot_speed, 0.1f, 2.0f,
   "Helix sprinkler shot speed as a share of boss shot speed")

TF(boss_helix_counter_rate, 0.0f, 4.0f,
   "how much faster the Helix special counter-sprinkler swings than the main one")

TF(boss_helix_ring_interval, 0.5f, 12.0f,
   "seconds between Helix pod rings from phase 2")

TI(boss_helix_ring_shots, 3, 21,
   "shots in a Helix pod ring before variant extras")

TI(boss_helix_ring_gap, 0, 6,
   "shots left out to make the gap in a Helix pod ring")

TF(boss_helix_ring_speed, 0.1f, 2.0f,
   "Helix pod ring shot speed as a share of boss shot speed")

TF(boss_stinger_fan_spread, 0.0f, 0.6f,
   "radians between shots in a Stinger fan")

TF(boss_stinger_mine_interval, 0.5f, 16.0f,
   "seconds between Stinger mines from phase 2")

TF(boss_stinger_mine_spread, 0.0f, 400.0f,
   "units a Stinger mine may land left or right of the boss")

TI(boss_stinger_salvo, 0, 7,
   "missiles in the Stinger special salvo")

TF(boss_stinger_salvo_angle, 0.0f, 1.5f,
   "radians between missiles in the Stinger special salvo")

TI(boss_bastion_ring_shots, 3, 31,
   "shots in a Bastion arc burst before variant extras")

TI(boss_bastion_ring_gap, 0, 8,
   "shots left out to make the gap in a Bastion arc burst")

TF(boss_bastion_ring_speed, 0.1f, 2.0f,
   "Bastion arc shot speed as a share of boss shot speed")

TF(boss_bastion_drone_interval, 0.5f, 20.0f,
   "seconds between Bastion drone pairs from phase 2")

TF(boss_bastion_special_cooldown, 0.5f, 18.0f,
   "seconds between Bastion missile specials")

TF(boss_hp_growth, 0.0f, 3.0f,
   "extra boss core health per later boss met, as a share of the first")

TF(boss_turret_hp_growth, 0.0f, 2.0f,
   "extra boss part health per later boss met, as a share of the first")

TF(boss_bomb_drop_speed, 0.0f, 600.0f,
   "starting fall speed of a boss bomb, units per second")

TF(boss_laser_erase_height, 0.0f, 800.0f,
   "height in units of the barrier band the Warden laser burns away")

TF(boss_beam_hit_frac, 0.0f, 2.0f,
   "share of the player hit width that counts against the Prism beam")

TFA(boss_warden_interval, 3, 0.0f, 6.0f,
    "WARDEN: seconds between attacks (x the difficulty's fire rate)", "phase 1 2 3")
TFA(boss_hive_shot_interval, 3, 0.0f, 8.0f,
    "HIVE: seconds between shots (x the difficulty's fire rate)", "phase 1 2 3")
TFA(boss_hive_drone_interval, 3, 0.0f, 18.0f,
    "HIVE: seconds between drones (x the difficulty's fire rate)", "phase 1 2 3")
TFA(boss_prism_ring_interval, 3, 0.0f, 9.7f,
    "PRISM: seconds between rings (x the difficulty's fire rate)", "phase 1 2 3")
TFA(boss_stinger_fan_interval, 3, 0.0f, 6.5f,
    "STINGER: seconds between fans (x the difficulty's fire rate)", "phase 1 2 3")
TFA(boss_stinger_missile_interval, 3, 0.0f, 18.0f,
    "STINGER: seconds between missiles (x the difficulty's fire rate)", "phase 1 2 3")
TIA(boss_stinger_fan, 3, 0, 20,
    "STINGER: shots in each fan (x the difficulty's fire rate)", "phase 1 2 3")
TFA(boss_bastion_ring_interval, 3, 0.0f, 11.0f,
    "BASTION: seconds between rings (x the difficulty's fire rate)", "phase 1 2 3")

TFA(boss_patrol_scale, 6, 0.0f, 5.2f,
    "how fast each boss patrols, x boss_patrol_speed (a fortress is slow)", "warden hive prism helix stinger bastion")

TIA(boss_fire_fan_tier1, 3, 0, 12,
    "boss aimed fans: shots per fan, boss tier 1 (the first boss of a game is tier 1)", "phase 1 2 3")
TIA(boss_fire_fan_tier2, 3, 0, 20,
    "boss aimed fans: shots per fan, boss tier 2 (the first boss of a game is tier 1)", "phase 1 2 3")
TIA(boss_fire_fan_tier3, 3, 0, 20,
    "boss aimed fans: shots per fan, boss tier 3 and later (the first boss of a game is tier 1)", "phase 1 2 3")
TFA(boss_fire_spread, 3, 0.0f, 1.22f,
    "radians between the shots of a boss fan", "tier 1 2 3+")
TFA(boss_fire_max_angle, 3, 0.0f, 4.9f,
    "how far from straight down a boss may aim, radians", "tier 1 2 3+")
TFA(boss_fire_interval_scale, 3, 0.0f, 5.2f,
    "x the time between boss fans", "tier 1 2 3+")

TF(boss_special_spawn_delay, 0.0f, 10.0f,
   "seconds on the special timer when a boss arrives")
TF(boss_bastion_spin_phase1, 0.0f, 8.0f,
   "Bastion shield turn speed in phase 1, radians per second")
TF(boss_helix_turn_late, 0.0f, 6.0f,
   "Helix sprinkler swing speed from phase 2, radians per second")
TI(boss_helix_arms_late, 1, 6,
   "Helix sprinkler arms from phase 2")
TF(boss_helix_counter_speed, 0.1f, 2.0f,
   "Helix special counter-sprinkler shot speed as a share of boss shot speed")
TF(boss_hive_mine_drop_y, 0.0f, 240.0f,
   "how far below the Hive core its mines appear, units")
TF(boss_hive_swarm_left, 0.0f, 300.0f,
   "how far left of the Hive core the first swarm drone appears, units")
TF(boss_hive_swarm_step, 0.0f, 200.0f,
   "sideways gap between Hive swarm drones, units")
TF(boss_hive_swarm_drop_y, 0.0f, 240.0f,
   "how far below the Hive core the swarm drones appear, units")

TF(boss_drop_y, 0.0f, 280.0f,
   "the boss drops Splitlings and bombs this far below its core, units before scale")
TI(fx_boss_shot_spark_every, 0, 16,
   "every n-th boss shot gets a muzzle spark puff")
TI(fx_sparks_boss_shot, 0, 12,
   "sparks of a boss muzzle puff, count")
TI(fx_sparks_missile_launch, 0, 24,
   "sparks when the boss launches a missile, count")
TF(boss_laser_wall_probe, 0.0f, 1.0f,
   "part of the laser width that looks for the wall top under the beam, fraction")
TI(fx_sparks_laser_floor, 0, 12,
   "sparks where the boss laser burns a wall, count per 4 ticks")
TI(fx_sparks_boss_phase, 0, 120,
   "sparks when the boss enters a new phase, count")
TF(boss_capsule_drop_y, 0.0f, 240.0f,
   "capsules from the boss drop this far below its core, units before scale")
TI(fx_sparks_boss_shield_hit, 0, 20,
   "sparks when a shot hits the Bastion shield, count")
TI(fx_sparks_boss_turret_hit, 0, 32,
   "sparks when a shot hits a boss turret, count")
TI(fx_sparks_boss_core_hit, 0, 40,
   "sparks when a shot hits the boss core, count")
TF(boss_spray_muzzle_up, 0.0f, 24.0f,
   "spray shots start this far above the boss bottom edge, units")
TF(boss_warden_core_muzzle_y, 0.0f, 160.0f,
   "the Warden core fires from this far below its centre, units before scale")
TF(boss_hive_bay_drop_y, 0.0f, 120.0f,
   "Hive drones launch this far below a bay, units before scale")
TF(boss_stinger_nose_up, 0.0f, 80.0f,
   "Stinger fans fire from this far above its bottom edge, units")
TF(boss_bastion_drone_x, 0.0f, 800.0f,
   "Bastion drones launch this far left and right of its centre, units before scale")
TF(boss_bastion_missile_x, 0.0f, 600.0f,
   "Bastion special missiles launch this far left and right of its centre, units before scale")

TF(boss_special_cooldown, 0.0f, 36.0f,
   "base seconds between boss specials (laser, Bastion drones), x the variant and fire rate")
TF(boss_bastion_drone_dy, 0.0f, 240.0f,
   "BASTION: drones launch this far below its centre (x world scale)")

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
TF(demo_seconds, 0.0f, 240.0f,
   "longest a demo runs before going back to the title")
TF(demo_game_over, 0.0f, 12.0f,
   "seconds of GAME OVER shown before the demo leaves")

TSECTION("Difficulty levels")
TFA(difficulty_enemy_speed, 4, 0.0f, 4.9f,
    "formation speed multiplier", "easy normal hard insane")
TFA(difficulty_enemy_fire_rate, 4, 0.0f, 5.2f,
    "how often enemies shoot (2 = twice as often)", "easy normal hard insane")
TFA(difficulty_enemy_bullet_speed, 4, 0.0f, 4.6f,
    "enemy bullet speed multiplier", "easy normal hard insane")
TIA(difficulty_extra_enemy_bullets, 4, -4, 8,
    "added to the cap on enemy bullets on screen", "easy normal hard insane")
TIA(difficulty_lives, 4, 0, 20,
    "lives at the start of a game", "easy normal hard insane")
TFA(difficulty_respawn_invuln, 4, 0.0f, 10.0f,
    "seconds of invulnerability after respawning", "easy normal hard insane")
TFA(difficulty_score_multiplier, 4, 0.0f, 8.0f,
    "harder levels score more (applied to all points)", "easy normal hard insane")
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
TIA(difficulty_pressure_head_start, 4, 0, 16,
    "harder levels start this many waves further along the wave curve", "easy normal hard insane")
TFA(difficulty_pressure_scale, 4, 0.0f, 4.0f,
    "x the wave curve (Easy climbs less high)", "easy normal hard insane")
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

TSECTION("Feel: shake, hit-stop, music, space")
TF(shake_trauma_max, 0.0f, 1.0f,
   "the most trauma (screen shake) can add up to; the visible shake is trauma squared")
TF(shake_bonus_perfect, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) for a perfect bonus stage")
TF(shake_bonus_hit, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) for shooting down a bonus-stage flyer")
TF(shake_enemy_killed, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) for every enemy kill")
TF(shake_player_death, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when the player ship is destroyed")
TF(music_game_over, 0.0f, 1.0f,
   "music intensity (0 calm .. 1 full) on the game over screen")
TF(music_upgrade, 0.0f, 1.0f,
   "music intensity (0..1) while choosing an upgrade")
TF(music_bonus, 0.0f, 1.0f,
   "music intensity (0..1) during a bonus stage")
TF(music_bonus_result, 0.0f, 1.0f,
   "music intensity (0..1) on the bonus stage score card")
TF(music_wave_intro, 0.0f, 1.0f,
   "music intensity (0..1) during the wave intro")
TF(music_player_dead, 0.0f, 1.0f,
   "music intensity (0..1) while the player is dead")
TF(music_boss_base, 0.0f, 1.0f,
   "music intensity (0..1) in a boss fight before the per-phase step (phase 1 = base + one step)")
TF(music_boss_per_phase, 0.0f, 1.0f,
   "music intensity (0..1) added per boss phase")
TF(music_low_top_y, 0.0f, 1080.0f,
   "music: the formation height (y, units) at which its danger starts rising (full danger at the ship)")
TF(music_shots_full, 1.0f, 100.0f,
   "music: this many enemy shots on screen count as full danger")
TF(music_grid_left_frac, 0.01f, 1.0f,
   "music: danger rises as the grid falls below this fraction of its enemies (full at none left)")
TF(music_base, 0.0f, 1.0f,
   "music intensity (0..1) in play with no danger at all")
TF(music_danger_weight, 0.0f, 1.0f,
   "music intensity (0..1) added at full danger, on top of the base")
TF(music_last_life, 0.0f, 1.0f,
   "music intensity (0..1) added on the last life")
TF(space_bonus_speed, 0.0f, 50.0f,
   "star speed during a bonus stage (x the cruising speed)")
TF(space_bonus_result_speed, 0.0f, 50.0f,
   "star speed on the bonus stage score card (x the cruising speed)")
TF(space_dead_speed, 0.0f, 50.0f,
   "star speed while the player is dead (x the cruising speed)")
TF(space_game_over_speed, 0.0f, 50.0f,
   "star speed on the game over screen (x the cruising speed)")
TF(space_upgrade_speed, 0.0f, 50.0f,
   "star speed while choosing an upgrade (x the cruising speed)")
TF(space_boss_speed, 0.0f, 50.0f,
   "the fastest the stars fly in a boss fight (x the cruising speed)")
TI(space_waves_per_planet, 1, 20,
   "waves per planet in the background (a new planet every this many waves)")
TF(boss_smoke_rate, 0.0f, 60.0f,
   "smoke puffs per second from each damage spot of a hurt boss")
TF(shake_enemy_crash, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a flying enemy crashes into a wall or the ship")
TF(shake_mine, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a mine explodes")
TF(shake_bomb_wall, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a bomb hits a wall")
TF(shake_emp, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when an EMP wave event goes off")
TF(shake_meteor_ground, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a meteor hits the ground")
TF(emp_shield_flash, 0.0f, 2.0f,
   "how long a Shielded enemy flashes when an EMP strips its shield, seconds")
TF(shake_boss_phase, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a boss enters a new phase")
TF(shake_boss_laser, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a boss laser fires")
TF(shake_boss_explosion, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) for each explosion while a boss dies")
TF(shake_boss_final_blast, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) for the final blast of a dying boss")
TF(shake_boss_destroyed, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a boss is destroyed")
TF(shake_boss_turret, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a boss turret is destroyed")
TF(shake_boss_core_hit, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) for each shot that damages a boss core")
TF(shake_shield_hit, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a shot hits an enemy shield")
TF(shake_smart_bomb, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when a smart bomb goes off")
TF(shake_shield_broken, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when the player shield breaks")
TF(shake_carrier_destroyed, 0.0f, 1.0f,
   "screen shake (trauma, 0..1) when the power-up carrier is destroyed")
TF(space_speed_ease, 0.1f, 30.0f,
   "how fast the star speed eases to its target, per second (higher = snappier)")
TF(space_sway_ease, 0.1f, 30.0f,
   "how fast the starfield sway follows the ship, per second")
TF(space_warp_peak, 1.0f, 100.0f,
   "top star speed of the wave-intro warp (x the cruising speed)")
TF(space_warp_end, 0.0f, 10.0f,
   "when the wave-intro warp is over, seconds into the intro (keep below wave_intro_time)")
TF(space_warp_rise, 0.01f, 10.0f,
   "how long the wave-intro warp takes to reach its peak, seconds")
TF(space_warp_hold_end, 0.0f, 10.0f,
   "when the wave-intro warp starts slowing down, seconds into the intro")
TF(space_warp_fall, 0.01f, 10.0f,
   "how long the wave-intro warp takes to slow down, seconds (keep equal to space_warp_end minus space_warp_hold_end)")
TF(space_menu_speed, 0.0f, 50.0f,
   "star speed behind the menus (x the cruising speed)")
TF(shake_wave_clear, 0.0f, 1.0f,
   "screen shake when a wave is cleared (0..1 trauma)")
TF(shake_ground_blast, 0.0f, 1.0f,
   "screen shake for a blast on the ground (bomb, Splitling, Kamikaze)")
TF(shake_shot_down, 0.0f, 1.0f,
   "screen shake when a shot hits an enemy shot, bomb or missile")

TF(enemy_hit_flash_time, 0.0f, 1.18f,
   "seconds an enemy flashes white when hit")
TF(elite_charge_glow, 0.0f, 2.0f,
   "seconds an Elite core glows before a burst")
TF(player_trail_life, 0.0f, 1.072f,
   "seconds a piece of the ship trail lasts")
TF(enemy_trail_life, 0.0f, 1.12f,
   "seconds a piece of a diving enemy trail lasts")
TF(space_planet_speed, 0.0f, 1.24f,
   "planets drift at this fraction of the near stars' speed")
TF(space_menu_planet_period, 0.0f, 8000.0f,
   "menus: planet-space units from one planet to the next")
TF(music_intensity_rise, 0.0f, 6.0f,
   "how fast the music intensity rises, per second")
TF(music_intensity_fall, 0.0f, 16.0f,
   "how fast the music intensity falls, per second")
TF(shake_max_offset, 0.0f, 72.0f,
   "screen shake offset at full trauma, design units")
TF(space_nebula_brightness, 0.0f, 2.6f,
   "brightness of the nebula background image")
TF(space_bg_fade_time, 0.0f, 6.0f,
   "seconds a new wave's background takes to fade in")
TF(space_base_speed, 0.0f, 170.0f,
   "near-layer star speed when cruising, units/s")

TI(fx_sparks_bonus_group, 0, 120,
   "gold sparks when a whole bonus-stage flight is shot, count")
TF(space_star_margin, 0.0f, 320.0f,
   "stars wrap this far outside the screen, units")
TF(space_twinkle_base, 0.0f, 2.0f,
   "star brightness at the middle of a twinkle, x")
TF(space_twinkle_amp, 0.0f, 2.0f,
   "how much a star brightness twinkles up and down, x")
TF(space_shooting_star_slot, 0.0f, 24.0f,
   "seconds per shooting-star slot (at most one shooting star each)")
TF(space_shooting_star_life, 0.0f, 2.8f,
   "seconds a shooting star is visible")
TF(space_comet_slot, 0.0f, 360.0f,
   "seconds per comet slot (at most one comet each)")
TF(space_comet_life, 0.0f, 120.0f,
   "seconds a comet takes to cross the sky")
TF(space_comet_skip, 0.0f, 1.0f,
   "chance that a comet slot stays empty, 0..1")
TF(space_planet_parallax, 0.0f, 0.024f,
   "how far the planet slides with the ship sway, x")
TF(space_planet_dim_boss, 0.0f, 2.0f,
   "planet brightness during a boss fight, x")
TF(space_planet_dim, 0.0f, 2.0f,
   "planet brightness, x (a backdrop, never brighter than the action)")
TF(audio_pan_width, 0.0f, 1.0f,
   "how far sounds pan towards one ear, 0 = centre .. 1 = fully one side")

TSECTION("Menus layout")
TF(title_row_height, 40.0f, 120.0f,
   "row height of the title menu, px")
TF(title_glow_in_time, 0.1f, 5.0f,
   "seconds the logo takes to glow up at start-up")
TF(title_pulse_speed, 0.1f, 10.0f,
   "speed of the logo glow pulse, radians per second")
TF(title_logo_y, 0.0f, 1080.0f,
   "top of the NEON BULWARK logo text, px")
TF(title_logo_size, 20.0f, 300.0f,
   "text size of the NEON BULWARK logo, px")
TF(title_logo_line_y, 0.0f, 1080.0f,
   "y of the line under the logo, px")
TF(title_logo_line_width, 0.5f, 20.0f,
   "thickness of the line under the logo, px")
TF(title_sweep_period, 1.0f, 60.0f,
   "seconds between light sweeps across the logo")
TF(title_sweep_y, 0.0f, 1080.0f,
   "y of the light sweep across the logo, px")
TF(title_sweep_width, 10.0f, 600.0f,
   "width of the light sweep sprite, px")
TF(title_sweep_height, 10.0f, 1000.0f,
   "height of the light sweep sprite, px")
TF(title_sweep_angle, -1.5f, 1.5f,
   "tilt of the light sweep, radians")
TF(title_subtitle_y, 0.0f, 1080.0f,
   "y of the HOLD THE LINE subtitle, px")
TF(title_menu_y, 0.0f, 1080.0f,
   "top of the title menu, px")
TF(title_menu_width, 100.0f, 1900.0f,
   "width of the title menu, px")
TF(title_hiscore_y, 0.0f, 1080.0f,
   "y of the hi score line on the title, px")
TF(title_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the title, px")
TF(title_hint_size, 8.0f, 80.0f,
   "text size of the key hint line on the title, px")
TF(launch_row_height, 40.0f, 150.0f,
   "row height of the launch menu, px")
TF(launch_ship_x, 0.0f, 1920.0f,
   "x of the ship preview, px")
TF(launch_ship_y, 0.0f, 1080.0f,
   "y of the ship preview, px")
TF(launch_ship_scale, 0.2f, 6.0f,
   "scale of the ship preview")
TF(launch_ship_name_dy, 0.0f, 400.0f,
   "distance from the ship preview down to its name, px")
TF(launch_ship_name_size, 8.0f, 120.0f,
   "text size of the ship name, px")
TF(launch_locked_dy, 0.0f, 400.0f,
   "distance from the ship preview up to LOCKED, px")
TF(launch_ship_about_dy, 0.0f, 400.0f,
   "distance from the ship preview down to its description line, px")
TF(launch_ship_stats_dy, 0.0f, 400.0f,
   "distance from the ship preview down to its speed and gun line, px")
TF(launch_heading_y, 0.0f, 1080.0f,
   "y of the LAUNCH heading, px")
TF(launch_heading_size, 20.0f, 200.0f,
   "text size of the LAUNCH heading, px")
TF(launch_heading_line_y, 0.0f, 1080.0f,
   "y of the line under the LAUNCH heading, px")
TF(launch_menu_shift, -900.0f, 900.0f,
   "sideways shift of the launch menu to make room for the ship, px")
TF(launch_menu_y, 0.0f, 1080.0f,
   "top of the launch menu, px")
TF(launch_menu_width, 100.0f, 1900.0f,
   "width of the launch menu, px")
TF(launch_divider_x, 0.0f, 1920.0f,
   "x of the divider between menu and ship preview, px")
TF(launch_divider_top, 0.0f, 1080.0f,
   "top of the divider between menu and ship preview, px")
TF(launch_divider_bottom, 0.0f, 1080.0f,
   "bottom of the divider between menu and ship preview, px")
TF(launch_hiscore_y, 0.0f, 1080.0f,
   "y of the hi score line on the launch screen, px")
TF(launch_hiscore_size, 8.0f, 120.0f,
   "text size of the hi score line on the launch screen, px")
TF(launch_mode_about_y, 0.0f, 1080.0f,
   "y of the line describing the chosen mode, px")
TF(launch_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the launch screen, px")
TF(launch_dev_note_y, 0.0f, 1080.0f,
   "y of the dev all ships unlocked note, px")
TF(settings_row_height, 30.0f, 120.0f,
   "row height of the settings menu, px")
TF(settings_heading_y, 0.0f, 1080.0f,
   "y of the SETTINGS heading, px")
TF(settings_heading_size, 20.0f, 200.0f,
   "text size of the SETTINGS heading, px")
TF(settings_menu_y, 0.0f, 1080.0f,
   "top of the settings menu, px")
TF(settings_menu_width, 100.0f, 1900.0f,
   "width of the settings menu, px")
TF(settings_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the settings screen, px")
TF(settings_hint_size, 8.0f, 80.0f,
   "text size of the key hint line on the settings screen, px")
TF(access_heading_y, 0.0f, 1080.0f,
   "y of the ACCESSIBILITY heading, px")
TF(access_heading_size, 20.0f, 200.0f,
   "text size of the ACCESSIBILITY heading, px")
TF(access_menu_y, 0.0f, 1080.0f,
   "top of the accessibility menu, px")
TF(access_menu_width, 100.0f, 1900.0f,
   "width of the accessibility menu, px")
TF(access_info_y, 0.0f, 1080.0f,
   "y of the line explaining the chosen option, px")
TF(access_info_size, 8.0f, 80.0f,
   "text size of the line explaining the chosen option, px")
TF(access_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the accessibility screen, px")
TF(access_hint_size, 8.0f, 80.0f,
   "text size of the key hint line on the accessibility screen, px")
TF(controls_heading_y, 0.0f, 1080.0f,
   "y of the CONTROLS heading, px")
TF(controls_heading_size, 20.0f, 200.0f,
   "text size of the CONTROLS heading, px")
TF(controls_menu_y, 0.0f, 1080.0f,
   "top of the controls menu, px")
TF(controls_menu_width, 100.0f, 1900.0f,
   "width of the controls menu, px")
TF(controls_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the controls screen, px")
TF(controls_hint_size, 8.0f, 80.0f,
   "text size of the key hint line on the controls screen, px")
TF(controls_note_y, 0.0f, 1080.0f,
   "y of the always-working menu keys note, px")
TF(controls_note_size, 8.0f, 80.0f,
   "text size of the always-working menu keys note, px")
TF(help_pic_x, 0.0f, 1920.0f,
   "x of the picture on each help row, px")
TF(help_text_x, 0.0f, 1920.0f,
   "x where the text of each help row starts, px")
TF(help_pickup_size, 8.0f, 200.0f,
   "size of a capsule picture on the help pages, px")
TF(help_pickup_scale, 0.2f, 5.0f,
   "glow scale of a capsule picture on the help pages")
TF(help_line1_size, 8.0f, 80.0f,
   "text size of the first line of a help row, px")
TF(help_line2_dy, 0.0f, 150.0f,
   "distance from the first to the second line of a help row, px")
TF(help_line2_size, 8.0f, 80.0f,
   "text size of the second line of a help row, px")
TF(help_heading_y, 0.0f, 1080.0f,
   "y of the help page heading, px")
TF(help_heading_size, 20.0f, 200.0f,
   "text size of the help page heading, px")
TF(help_rows_top, 0.0f, 1080.0f,
   "y of the first row on a help page, px")
TF(help_row_step, 20.0f, 300.0f,
   "distance between rows on a help page, px")
TF(help_footer_y, 0.0f, 1080.0f,
   "y of the page number line, px")
TF(help_footer_size, 8.0f, 80.0f,
   "text size of the page number line, px")
TF(help_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the help pages, px")
TF(help_hint_size, 8.0f, 80.0f,
   "text size of the key hint line on the help pages, px")
TF(achievements_heading_y, 0.0f, 1080.0f,
   "y of the STATS and ACHIEVEMENTS headings, px")
TF(achievements_sub_y, 0.0f, 1080.0f,
   "y of the line under the STATS and ACHIEVEMENTS headings, px")
TF(achievements_stats_left_x, 0.0f, 1920.0f,
   "x of the left stats column, px")
TF(achievements_stats_right_x, 0.0f, 1920.0f,
   "x of the right stats column, px")
TF(achievements_stats_col_width, 100.0f, 1900.0f,
   "width of a stats column, px")
TF(achievements_stats_top, 0.0f, 1080.0f,
   "y of the first stats row, px")
TF(achievements_stats_step, 10.0f, 200.0f,
   "distance between stats rows, px")
TF(achievements_stats_size, 8.0f, 80.0f,
   "text size of the stats rows, px")
TF(achievements_arrow_width, 0.5f, 10.0f,
   "line thickness of the scroll arrows, px")
TF(achievements_select_pad, 0.0f, 200.0f,
   "how far the selection box reaches past a row on each side, px")
TF(achievements_select_pulse_speed, 0.1f, 30.0f,
   "speed of the selection box pulse, radians per second")
TF(achievements_icon_dx, 0.0f, 300.0f,
   "distance from the row text left back to the icon centre, px")
TF(achievements_name_size, 8.0f, 100.0f,
   "text size of an achievement name, px")
TF(achievements_desc_dy, 0.0f, 150.0f,
   "distance from a row top down to the description, px")
TF(achievements_desc_size, 8.0f, 80.0f,
   "text size of an achievement description, px")
TF(achievements_bar_dy, 0.0f, 150.0f,
   "distance from a row top down to the progress bar, px")
TF(achievements_bar_height, 2.0f, 60.0f,
   "height of the progress bar, px")
TF(achievements_empty_y, 0.0f, 1080.0f,
   "y of the no achievements loaded message, px")
TF(achievements_arrow_up_gap, 0.0f, 200.0f,
   "distance from the list top up to the more-above arrow, px")
TF(achievements_arrow_down_gap, 0.0f, 200.0f,
   "distance from the list bottom down to the more-below arrow, px")
TF(hiscores_heading_y, 0.0f, 1080.0f,
   "y of the HIGH SCORES heading, px")
TF(hiscores_heading_size, 20.0f, 200.0f,
   "text size of the HIGH SCORES heading, px")
TF(hiscores_heading_line_y, 0.0f, 1080.0f,
   "y of the line under the HIGH SCORES heading, px")
TF(hiscores_table_name_y, 0.0f, 1080.0f,
   "y of the mode and difficulty line, px")
TF(hiscores_table_name_size, 8.0f, 120.0f,
   "text size of the mode and difficulty line, px")
TF(hiscores_date_y, 0.0f, 1080.0f,
   "y of the daily date line, px")
TF(hiscores_rank_x, 0.0f, 1920.0f,
   "x of the rank column (right edge), px")
TF(hiscores_name_x, 0.0f, 1920.0f,
   "x of the name column, px")
TF(hiscores_score_x, 0.0f, 1920.0f,
   "x of the score column (right edge), px")
TF(hiscores_wave_x, 0.0f, 1920.0f,
   "x of the wave column (right edge), px")
TF(hiscores_ship_x, 0.0f, 1920.0f,
   "x of the ship column, px")
TF(hiscores_head_y, 0.0f, 1080.0f,
   "y of the column headings, px")
TF(hiscores_row_y, 0.0f, 1080.0f,
   "y of the first score row, px")
TF(hiscores_row_step, 10.0f, 200.0f,
   "distance between score rows, px")
TF(hiscores_row_size, 8.0f, 100.0f,
   "text size of the score rows, px")
TF(hiscores_highlight_pulse_speed, 0.1f, 30.0f,
   "speed of the new entry band pulse, radians per second")
TF(hiscores_highlight_x, 0.0f, 1920.0f,
   "x of the centre of the new entry band, px")
TF(hiscores_highlight_width, 100.0f, 1920.0f,
   "width of the new entry band, px")
TF(hiscores_highlight_gap, 0.0f, 50.0f,
   "how much shorter the new entry band is than a row, px")
TF(hiscores_ship_size, 8.0f, 100.0f,
   "text size of the ship name in a score row, px")
TF(hiscores_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the high scores screen, px")
TF(name_entry_pulse_speed, 0.1f, 30.0f,
   "speed of the glow pulse on the name entry screen, radians per second")
TF(name_entry_heading_y, 0.0f, 1080.0f,
   "y of the NEW HIGH SCORE heading, px")
TF(name_entry_heading_size, 20.0f, 200.0f,
   "text size of the NEW HIGH SCORE heading, px")
TF(name_entry_rank_y, 0.0f, 1080.0f,
   "y of the rank line, px")
TF(name_entry_rank_size, 8.0f, 100.0f,
   "text size of the rank line, px")
TF(name_entry_score_y, 0.0f, 1080.0f,
   "y of the score and wave line, px")
TF(name_entry_score_size, 8.0f, 120.0f,
   "text size of the score and wave line, px")
TF(name_entry_prompt_y, 0.0f, 1080.0f,
   "y of the ENTER YOUR INITIALS line, px")
TF(name_entry_prompt_size, 8.0f, 80.0f,
   "text size of the ENTER YOUR INITIALS line, px")
TF(name_entry_letter_size, 20.0f, 300.0f,
   "text size of the initials, px")
TF(name_entry_letter_gap, 20.0f, 400.0f,
   "distance between initials, px")
TF(name_entry_letters_y, 0.0f, 1080.0f,
   "top of the initials, px")
TF(name_entry_underline_gap, 0.0f, 100.0f,
   "gap from the initials down to their underline, px")
TF(name_entry_letters_shift, -400.0f, 400.0f,
   "how far the initials row sits left of centre to make room for OK, px")
TF(name_entry_underline_half, 5.0f, 200.0f,
   "half the width of a letter underline, px")
TF(name_entry_ok_shift, -400.0f, 400.0f,
   "how far OK sits left of its letter slot, px")
TF(name_entry_ok_size, 8.0f, 200.0f,
   "text size of OK, px")
TF(name_entry_ok_underline_half, 5.0f, 200.0f,
   "half the width of the underline under OK, px")
TF(name_entry_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the name entry screen, px")
TF(name_entry_hint_size, 8.0f, 80.0f,
   "text size of the key hint line on the name entry screen, px")
TF(pause_panel_top, 0.0f, 1080.0f,
   "top of the pause panel, px")
TF(pause_panel_bottom, 0.0f, 1080.0f,
   "bottom of the pause panel, px")
TF(pause_panel_half_width, 50.0f, 960.0f,
   "half the width of the pause panel, px")
TF(pause_heading_y, 0.0f, 1080.0f,
   "y of the PAUSED heading, px")
TF(pause_heading_size, 20.0f, 200.0f,
   "text size of the PAUSED heading, px")
TF(pause_menu_y, 0.0f, 1080.0f,
   "top of the pause menu, px")
TF(demo_label_size, 8.0f, 100.0f,
   "text size of the DEMO label, px")
TF(demo_hint_size, 8.0f, 80.0f,
   "text size of the PRESS ANY KEY hint, px")
TF(demo_gap, 0.0f, 300.0f,
   "gap between DEMO and PRESS ANY KEY, px")
TF(demo_hint_pulse_speed, 0.1f, 30.0f,
   "speed of the PRESS ANY KEY pulse, radians per second")

TF(menu_bar_block, 0.0f, 66.0f,
   "menu volume bar: block width (units)")
TF(menu_bar_gap, 0.0f, 24.0f,
   "menu volume bar: gap between blocks (units)")
TF(menu_chevron_pulse_base, 0.0f, 30.0f,
   "menu chevrons: base distance added beyond the gap (units)")
TF(menu_chevron_pulse_amp, 0.0f, 18.0f,
   "menu chevrons: how far they pulse in and out (units)")
TF(menu_chevron_pulse_speed, 0.0f, 18.0f,
   "menu chevrons: pulse speed (radians per second)")
TF(menu_chevron_gap, 0.0f, 90.0f,
   "menu chevrons: gap from the item text (units)")
TF(toast_hidden_margin, 0.0f, 30.0f,
   "achievement toast: extra distance above the screen when hidden (units)")
TF(toast_flash_time, 0.0f, 1.8f,
   "achievement toast: seconds the arrival flash fades over")
TF(toast_pulse_speed, 0.0f, 15.0f,
   "achievement toast: frame pulse speed (radians per second)")
TF(toast_frame_width, 0.0f, 9.0f,
   "achievement toast: frame line width (units)")
TF(toast_header_y, 0.0f, 54.0f,
   "achievement toast: header top, below the panel top (units)")
TF(toast_header_size, 0.0f, 66.0f,
   "achievement toast: header text size (units)")
TF(toast_name_y, 0.0f, 168.0f,
   "achievement toast: name top, below the panel top (units)")
TF(toast_name_size, 0.0f, 138.0f,
   "achievement toast: name text size (units)")

TF(title_idle_seconds, 0.0f, 100.0f,
   "seconds idle on the title before the demo starts")
TF(toast_slide_time, 0.0f, 1.4000000000000001f,
   "seconds the achievement popup slides in (and out)")
TF(toast_hold_time, 0.0f, 13.0f,
   "seconds the achievement popup stays fully visible")
TF(toast_width, 0.0f, 3100.0f,
   "achievement popup width")
TF(toast_height, 0.0f, 500.0f,
   "achievement popup height")
TF(toast_top, 0.0f, 72.0f,
   "achievement popup top edge when fully in")
TF(screen_fade_time, 0.0f, 1.4000000000000001f,
   "seconds a new screen takes to fade in from black")
TF(menu_repeat_delay, 0.0f, 1.4000000000000001f,
   "hold a direction this long before menus repeat")
TF(menu_repeat_interval, 0.0f, 1.09f,
   "then the menu moves this often, seconds")
TF(menu_stick_threshold, 0.0f, 2.0f,
   "how far a stick must be pushed to move in a menu (0..1)")
TF(menu_row_height, 0.0f, 300.0f,
   "default menu row height")
TF(menu_text_size, 0.0f, 140.0f,
   "menu item text size")
TF(input_stick_deadzone, 0.0f, 1.2f,
   "stick dead zone (0..1): smaller moves are ignored")
TF(achievements_list_top, 0.0f, 1000.0f,
   "achievements list: top of the list")
TF(achievements_row_height, 0.0f, 370.0f,
   "achievements list: row height")
TF(achievements_row_width, 0.0f, 5200.0f,
   "achievements list: row width")
TF(achievements_bar_width, 0.0f, 1100.0f,
   "achievements list: progress bar width")
TF(name_entry_repeat_delay, 0.0f, 1.4000000000000001f,
   "name entry: hold UP/DOWN this long before letters run")
TF(name_entry_repeat_step, 0.0f, 1.08f,
   "name entry: then one letter every this many seconds")

TF(menu_bar_on_brightness, 0.0f, 4.0f,
   "brightness of a lit block in a menu value bar (multiplier)")
TF(toast_flash_reduced, 0.0f, 1.0f,
   "arrival flash strength kept when reduce flashing is on (multiplier)")
TF(toast_pulse_base, 0.0f, 2.0f,
   "brightness the toast frame pulses around (multiplier)")
TF(toast_pulse_amp, 0.0f, 1.0f,
   "how far the toast frame pulses up and down (multiplier)")
TF(toast_flash_strength, 0.0f, 3.0f,
   "extra toast frame brightness at the arrival flash peak (multiplier)")
TF(title_pulse_base, 0.0f, 3.0f,
   "brightness the title logo pulses around (multiplier)")
TF(title_pulse_amp, 0.0f, 1.0f,
   "how far the title logo pulses up and down (multiplier)")
TF(title_logo_line_dim, 0.1f, 5.0f,
   "the line under the logo is this many times dimmer than the logo (divisor)")
TF(title_subtitle_size, 0.0f, 84.0f,
   "text size of the HOLD THE LINE subtitle (units)")
TF(title_hiscore_size, 0.0f, 84.0f,
   "text size of the best score line on the title (units)")
TF(launch_locked_ship_alpha, 0.0f, 1.0f,
   "alpha of a locked ship drawing on the launch screen (0..1)")
TF(launch_locked_size, 0.0f, 84.0f,
   "text size of LOCKED over a locked ship (units)")
TF(launch_ship_about_size, 0.0f, 60.0f,
   "text size of the ship description or unlock line (units)")
TF(launch_ship_stats_size, 0.0f, 66.0f,
   "text size of the ship SPEED and GUN line (units)")
TF(launch_heading_brightness, 0.0f, 4.0f,
   "brightness of the LAUNCH heading (multiplier)")
TF(launch_heading_line_width, 0.0f, 9.0f,
   "line width of the line under the LAUNCH heading (units)")
TF(launch_divider_width, 0.0f, 6.0f,
   "line width of the divider between menu and ship (units)")
TF(launch_divider_alpha, 0.0f, 1.0f,
   "alpha of the divider between menu and ship (0..1)")
TF(launch_mode_about_size, 0.0f, 66.0f,
   "text size of the game mode description (units)")
TF(launch_hint_size, 0.0f, 66.0f,
   "text size of the key hint line on the launch screen (units)")
TF(launch_dev_note_size, 0.0f, 54.0f,
   "text size of the dev all ships unlocked note (units)")
TF(help_elite_icon_scale, 0.0f, 3.0f,
   "drawing scale of the Elite enemy picture on the help screen (multiplier)")
TF(help_enemy_icon_scale, 0.0f, 4.0f,
   "drawing scale of the other enemy pictures on the help screen (multiplier)")
TF(achievements_heading_size, 0.0f, 210.0f,
   "text size of the ACHIEVEMENTS and STATS headings (units)")
TF(achievements_sub_size, 0.0f, 84.0f,
   "text size of the line under the achievements and stats headings (units)")
TF(achievements_hint_y, 0.0f, 1080.0f,
   "y of the key hint line on the achievements and stats pages (units)")
TF(achievements_arrow_half_width, 0.0f, 54.0f,
   "half width of the more rows scroll arrow (units)")
TF(achievements_arrow_height, 0.0f, 48.0f,
   "height of the more rows scroll arrow (units)")
TF(achievements_select_inset, 0.0f, 12.0f,
   "how much shorter than half a row the selection box half height is (units)")
TF(achievements_select_pulse_base, 0.0f, 2.0f,
   "brightness the selection box pulses around (multiplier)")
TF(achievements_select_pulse_amp, 0.0f, 1.0f,
   "how far the selection box pulses up and down (multiplier)")
TF(achievements_select_dy, 0.0f, 18.0f,
   "how far the selection box sits above the row middle (units)")
TF(achievements_select_width, 0.0f, 6.0f,
   "line width of the selection box (units)")
TF(achievements_icon_bright_on, 0.0f, 4.0f,
   "brightness of an unlocked achievement icon (multiplier)")
TF(achievements_icon_bright_off, 0.0f, 1.0f,
   "brightness of a locked achievement icon (multiplier)")
TF(achievements_icon_dy, 0.0f, 24.0f,
   "how far the achievement icon sits above the row middle (units)")
TF(achievements_icon_size, 0.0f, 192.0f,
   "width and height of an achievement icon (units)")
TF(achievements_name_dy, 0.0f, 12.0f,
   "y of the achievement name below the row top (units)")
TF(achievements_progress_dy, 0.0f, 12.0f,
   "y of the progress count text below the row top (units)")
TF(achievements_progress_size, 0.0f, 66.0f,
   "text size of the progress count text (units)")
TF(achievements_status_dy, 0.0f, 60.0f,
   "y of the UNLOCKED or LOCKED text below the row top (units)")
TF(achievements_status_size, 0.0f, 84.0f,
   "text size of the UNLOCKED or LOCKED text (units)")
TF(achievements_bar_brightness, 0.0f, 4.0f,
   "brightness of the filled part of a progress bar (multiplier)")
TF(achievements_empty_size, 0.0f, 102.0f,
   "text size of the no achievements loaded line (units)")
TF(hiscores_heading_brightness, 0.0f, 4.0f,
   "brightness of the HIGH SCORES heading (multiplier)")
TF(hiscores_heading_line_width, 0.0f, 9.0f,
   "line width of the line under the HIGH SCORES heading (units)")
TF(hiscores_date_size, 0.0f, 72.0f,
   "text size of the TODAY date line (units)")
TF(hiscores_head_size, 0.0f, 66.0f,
   "text size of the NAME SCORE WAVE SHIP column heads (units)")
TF(hiscores_highlight_bright_base, 0.0f, 4.0f,
   "brightness the new score row text pulses around (multiplier)")
TF(hiscores_highlight_bright_amp, 0.0f, 2.0f,
   "how far the new score row text brightness pulses (multiplier)")
TF(hiscores_ship_alpha, 0.0f, 1.0f,
   "alpha of the ship name column relative to its row (0..1)")
TF(hiscores_hint_size, 0.0f, 66.0f,
   "text size of the key hint line on the high scores screen (units)")
TF(name_entry_pulse_base, 0.0f, 3.0f,
   "brightness the name entry highlights pulse around (multiplier)")
TF(name_entry_pulse_amp, 0.0f, 1.0f,
   "how far the name entry highlights pulse up and down (multiplier)")
TF(name_entry_heading_brightness, 0.0f, 4.0f,
   "brightness of the NEW HIGH SCORE heading (multiplier)")
TF(name_entry_letter_brightness, 0.0f, 4.0f,
   "brightness of the letter under the cursor (multiplier)")
TF(name_entry_letter_dim_alpha, 0.0f, 1.0f,
   "alpha of the letters not under the cursor (0..1)")
TF(name_entry_underline_width_sel, 0.0f, 12.0f,
   "line width of the underline under the cursor letter (units)")
TF(name_entry_underline_width, 0.0f, 6.0f,
   "line width of the underline under the other letters (units)")
TF(name_entry_arrow_alpha, 0.0f, 1.0f,
   "alpha of the up and down arrows around the cursor letter (0..1)")
TF(name_entry_ok_brightness, 0.0f, 4.0f,
   "brightness of OK when the cursor is on it (multiplier)")
TF(name_entry_ok_dim_alpha, 0.0f, 1.0f,
   "alpha of OK when the cursor is not on it (0..1)")
TF(name_entry_ok_underline_width, 0.0f, 12.0f,
   "line width of the underline under OK (units)")
TF(pause_panel_fill_alpha, 0.0f, 1.0f,
   "alpha of the pause panel fill (0..1)")
TF(demo_label_alpha, 0.0f, 1.0f,
   "alpha of the DEMO label (0..1)")
TF(demo_hint_pulse_base, 0.0f, 1.0f,
   "alpha the PRESS ANY KEY hint pulses around (0..1)")
TF(demo_hint_pulse_amp, 0.0f, 1.0f,
   "how far the PRESS ANY KEY hint alpha pulses up and down (0..1)")

TF(menu_chevron_size, 0.0f, 64.0f,
   "size of the chevrons beside the selected menu row")
TF(menu_chevron_width, 0.0f, 12.0f,
   "line width of the menu chevrons")
TF(name_entry_arrow_half, 0.0f, 88.0f,
   "name entry: half width of the up/down arrows")
TF(name_entry_arrow_gap, 0.0f, 72.0f,
   "name entry: gap between a letter and its arrows")
TF(name_entry_arrow_tip, 0.0f, 152.0f,
   "name entry: distance from a letter to its arrow tips")
TF(name_entry_arrow_width, 0.0f, 12.0f,
   "name entry: arrow line width")
TF(help_picture_dy, 0.0f, 80.0f,
   "help screen: picture offset below the row top")
TF(help_picture_box, 0.0f, 320.0f,
   "help screen: size of the box a picture is fitted into")
TF(title_sweep_margin, 0.0f, 400.0f,
   "title: the logo light sweep starts and ends this far outside the logo")
TF(achievements_hint_size, 0.0f, 88.0f,
   "achievements screen: hint text size")

TSECTION("HUD layout")
TF(hud_boss_bar_y, 0.0f, 1080.0f,
   "boss health bar: centre y (units)")
TF(hud_boss_bar_width, 0.0f, 1920.0f,
   "boss health bar: length (units)")
TF(hud_boss_bar_height, 0.0f, 36.0f,
   "boss health bar: thickness (units)")
TF(hud_boss_title_gap, 0.0f, 42.0f,
   "boss name: distance below the bar (units, grows with HUD size)")
TF(hud_boss_title_size, 0.0f, 54.0f,
   "boss name: text size (units)")
TF(hud_boss_bar_frame_width, 0.0f, 6.0f,
   "boss health bar: frame line width (units)")
TF(hud_weapon_y, 0.0f, 1080.0f,
   "power-up weapon line: top y of its name (units)")
TF(hud_weapon_text_size, 0.0f, 60.0f,
   "power-up weapon name: text size (units)")
TF(hud_weapon_pips_gap, 0.0f, 66.0f,
   "power-up weapon: gap from the name to the first level pip (units)")
TF(hud_weapon_pip_step, 0.0f, 66.0f,
   "power-up weapon: distance between level pips (units)")
TF(hud_weapon_row_dy, 0.0f, 30.0f,
   "power-up weapon: pips and time bar centre, below the text top (units)")
TF(hud_weapon_pip_half_h, 0.0f, 24.0f,
   "power-up weapon: level pip half height (units)")
TF(hud_weapon_pip_half_w, 0.0f, 21.0f,
   "power-up weapon: level pip half width (units)")
TF(hud_weapon_blink_rate_calm, 0.0f, 12.0f,
   "power-up weapon time bar: blink rate with reduce flashing (half-blinks per second)")
TF(hud_weapon_blink_rate, 0.0f, 18.0f,
   "power-up weapon time bar: blink rate (half-blinks per second)")
TF(hud_weapon_blink_time, 0.0f, 9.0f,
   "power-up weapon time bar blinks in the last this many seconds")
TF(hud_weapon_bar_gap, 0.0f, 30.0f,
   "power-up weapon: gap from the last pip to the time bar (units)")
TF(hud_weapon_bar_width, 0.0f, 480.0f,
   "power-up weapon: full time bar length (units)")
TF(hud_weapon_bar_height, 0.0f, 18.0f,
   "power-up weapon: time bar thickness (units)")
TF(hud_bottom_row_y, 0.0f, 1080.0f,
   "storage slots and active specials: centre y of the bottom row (units)")
TF(hud_storage_slot_w, 0.0f, 180.0f,
   "storage slot: width (units)")
TF(hud_storage_gap, 0.0f, 36.0f,
   "storage slots: gap between slots (units)")
TF(hud_storage_slot_h, 0.0f, 90.0f,
   "storage slot: height (units)")
TF(hud_storage_frame_width, 0.0f, 5.0f,
   "storage slot: frame line width, not selected (units)")
TF(hud_storage_pulse_speed, 0.0f, 1.0f,
   "selected storage slot: pulse speed (radians per tick)")
TF(hud_storage_frame_width_sel, 0.0f, 9.0f,
   "storage slot: frame line width when selected (units)")
TF(hud_storage_icon_size, 0.0f, 78.0f,
   "storage slot: special icon size (units)")
TF(hud_storage_text_dy, 0.0f, 27.0f,
   "storage slot letter and name: top y above the row centre (units)")
TF(hud_storage_text_size, 0.0f, 54.0f,
   "storage slot letter and selected name: text size (units)")
TF(hud_storage_name_gap, 0.0f, 48.0f,
   "selected special name: gap left of the slots (units)")
TF(hud_active_x, 0.0f, 960.0f,
   "active specials: first tag starts this far left of centre (units)")
TF(hud_active_text_dy, 0.0f, 27.0f,
   "active special name: top y above the row centre (units)")
TF(hud_active_text_size, 0.0f, 54.0f,
   "active special name: text size (units)")
TF(hud_active_bar_gap, 0.0f, 30.0f,
   "active special: gap from the name to its time bar (units)")
TF(hud_active_bar_height, 0.0f, 15.0f,
   "active special: time bar thickness (units)")
TF(hud_active_tag_gap, 0.0f, 90.0f,
   "active specials: gap between tags (units)")
TF(hud_upgrades_y, 0.0f, 1080.0f,
   "owned upgrade tags: top y (units)")
TF(hud_upgrades_text_size, 0.0f, 48.0f,
   "owned upgrade tags: text size (units)")
TF(hud_upgrades_gap, 0.0f, 54.0f,
   "owned upgrade tags: gap between tags (units)")
TF(hud_card_y, 0.0f, 1080.0f,
   "upgrade pick: card centre y (units)")
TF(hud_pick_title_y, 0.0f, 1080.0f,
   "upgrade pick: CHOOSE AN UPGRADE top y (units)")
TF(hud_pick_title_size, 0.0f, 168.0f,
   "upgrade pick: title text size (units)")
TF(hud_card_w, 0.0f, 640.0f,
   "upgrade pick: card width (units)")
TF(hud_card_h, 0.0f, 700.0f,
   "upgrade pick: card height (units)")
TF(hud_card_gap, 0.0f, 120.0f,
   "upgrade pick: gap between cards (units)")
TF(hud_card_lift, 0.0f, 36.0f,
   "upgrade pick: the selected card is lifted this much (units)")
TF(hud_card_frame_width_sel, 0.0f, 11.0f,
   "upgrade pick: selected card frame line width (units)")
TF(hud_card_frame_width, 0.0f, 6.0f,
   "upgrade pick: card frame line width (units)")
TF(hud_card_name_dy, 0.0f, 500.0f,
   "upgrade pick: upgrade name top, above the card centre (units)")
TF(hud_card_name_size, 0.0f, 102.0f,
   "upgrade pick: upgrade name text size (units)")
TF(hud_card_desc_size, 0.0f, 78.0f,
   "upgrade pick: description text size, largest (units)")
TF(hud_card_desc_margin, 0.0f, 120.0f,
   "upgrade pick: description must fit in the card width minus this (units)")
TF(hud_card_line1_dy, 0.0f, 500.0f,
   "upgrade pick: first description line top, above the card centre (units)")
TF(hud_card_line2_dy, -500.0f, 500.0f,
   "upgrade pick: second description line top, below the card centre (units)")
TF(hud_card_rank_dy, 0.0f, 500.0f,
   "upgrade pick: rank line top, below the card centre (units)")
TF(hud_card_rank_size, 0.0f, 66.0f,
   "upgrade pick: rank line text size (units)")
TF(hud_pick_hint_gap, 0.0f, 150.0f,
   "upgrade pick: hint top, below the cards (units)")
TF(hud_pick_hint_size, 0.0f, 84.0f,
   "upgrade pick: hint text size (units)")
TF(hud_pick_hint_pad_w, 0.0f, 180.0f,
   "upgrade pick: hint plate, extra width over the text (units)")
TF(hud_pick_hint_pad_h, 0.0f, 84.0f,
   "upgrade pick: hint plate, extra height over the text (units)")
TF(hud_event_blink_on, 0.0f, 1.0f,
   "wave event warning: shown for this part of each second (0..1)")
TF(hud_banner_y, 0.0f, 1080.0f,
   "centre banners (WAVE n, WARNING, BONUS STAGE, wave event): top y (units)")
TF(hud_event_title_size, 0.0f, 240.0f,
   "wave event warning: title text size (units)")
TF(hud_event_how_y, 0.0f, 1080.0f,
   "wave event warning: what-to-do line top y (units)")
TF(hud_event_how_size, 0.0f, 84.0f,
   "wave event warning: what-to-do line text size (units)")
TF(hud_counter_size, 0.0f, 72.0f,
   "EMP countdown and bonus hit counter: text size (units)")
TF(hud_overheat_y, 0.0f, 1080.0f,
   "GUN OVERHEATED: top y (units)")
TF(hud_overheat_size, 0.0f, 78.0f,
   "GUN OVERHEATED: text size (units)")
TF(hud_bonus_banner_time, 0.0f, 7.0f,
   "bonus stage: seconds its banner shows")
TF(hud_banner_size, 0.0f, 270.0f,
   "centre banners (WAVE n, WARNING, BONUS STAGE): text size (units)")
TF(hud_banner_sub_y, 0.0f, 1080.0f,
   "line under a centre banner (GET READY, modifiers, boss name): top y (units)")
TF(hud_bonus_sub_size, 0.0f, 90.0f,
   "bonus stage banner: subtitle text size (units)")
TF(hud_bonus_card_y, 0.0f, 1080.0f,
   "bonus score card: title top y (units)")
TF(hud_bonus_card_size, 0.0f, 240.0f,
   "bonus score card: title text size (units)")
TF(hud_bonus_hits_y, 0.0f, 1080.0f,
   "bonus score card: HITS line top y (units)")
TF(hud_bonus_points_y, 0.0f, 1080.0f,
   "bonus score card: BONUS line top y (units)")
TF(hud_perfect_pulse_speed, 0.0f, 18.0f,
   "bonus score card: PERFECT pulse speed (radians per second)")
TF(hud_perfect_y, 0.0f, 1080.0f,
   "bonus score card: PERFECT top y (units)")
TF(hud_perfect_size, 0.0f, 192.0f,
   "bonus score card: PERFECT text size (units)")
TF(hud_walls_pulse_speed, 0.0f, 24.0f,
   "WALLS UPGRADED: pulse speed (radians per second)")
TF(hud_large_shift, 0.0f, 60.0f,
   "centre lines move down this much per unit of extra HUD size (units)")
TF(hud_walls_text_size, 0.0f, 84.0f,
   "WALLS UPGRADED: text size (units)")
TF(hud_walls_line_gap, 0.0f, 150.0f,
   "WALLS UPGRADED: the COVER line is this far below it (units)")
TF(hud_walls_layout_size, 0.0f, 78.0f,
   "COVER line (new wall layout): text size (units)")
TF(hud_walls_twist_gap, 0.0f, 108.0f,
   "wall layout twist: top, below the COVER line (units)")
TF(hud_walls_twist_size, 0.0f, 54.0f,
   "wall layout twist: text size (units)")
TF(hud_top_label_y, 0.0f, 1080.0f,
   "top bar labels (SCORE, HI SCORE, WAVE): top y (units)")
TF(hud_top_label_size, 0.0f, 60.0f,
   "top bar labels (SCORE, HI SCORE, WAVE): text size (units)")
TF(hud_top_value_y, 0.0f, 1080.0f,
   "top bar values (score, hi-score): top y (units)")
TF(hud_top_value_size, 0.0f, 102.0f,
   "top bar values (score, hi-score): text size (units)")
TF(hud_combo_x, 0.0f, 1920.0f,
   "combo and medal lines: left x (units)")
TF(hud_combo_y, 0.0f, 1080.0f,
   "combo line: top y (units)")
TF(hud_combo_size, 0.0f, 60.0f,
   "combo and medal lines: text size (units)")
TF(hud_combo_bar_y, 0.0f, 1080.0f,
   "combo time bar: centre y (units)")
TF(hud_combo_bar_height, 0.0f, 12.0f,
   "combo time bar: thickness (units)")
TF(hud_medal_y, 0.0f, 1080.0f,
   "medal line: top y (units)")
TF(hud_lives_x, 0.0f, 1920.0f,
   "lives: first ship icon centre, left of the right screen edge (units)")
TF(hud_lives_step, 0.0f, 168.0f,
   "lives: distance between ship icons (units)")
TF(hud_lives_y, 0.0f, 1080.0f,
   "lives: ship icon centre y (units)")
TF(hud_lives_scale, 0.0f, 1.26f,
   "lives: ship icon size, times the real ship")
TF(hud_mods_y, 0.0f, 1080.0f,
   "wave modifiers line (top right): top y (units)")
TF(hud_mods_size, 0.0f, 48.0f,
   "wave modifiers line (top right): text size (units)")
TF(hud_warning_y, 0.0f, 1080.0f,
   "DEV / ASSISTED note: top y (units)")
TF(hud_warning_size, 0.0f, 54.0f,
   "DEV / ASSISTED notes: text size (units)")
TF(hud_warning_y2, 0.0f, 1080.0f,
   "ASSISTED note under a DEV note: top y (units)")
TF(hud_boss_warning_blink_on, 0.0f, 1.0f,
   "boss WARNING banner: shown for this part of each second (0..1)")
TF(hud_walls_y, 0.0f, 1080.0f,
   "WALLS UPGRADED line: top y (units)")
TF(hud_walls_y_mods, 0.0f, 1080.0f,
   "WALLS UPGRADED line on a modified wave (below BONUS UP): top y (units)")
TF(hud_mods_banner_size, 0.0f, 120.0f,
   "wave intro: modifier names text size (units)")
TF(hud_bonus_up_y, 0.0f, 1080.0f,
   "wave intro: BONUS UP top y (units)")
TF(hud_bonus_up_size, 0.0f, 72.0f,
   "wave intro: BONUS UP text size (units)")
TF(hud_game_over_y, 0.0f, 1080.0f,
   "GAME OVER: top y (units)")
TF(hud_game_over_size, 0.0f, 330.0f,
   "GAME OVER: text size (units)")
TF(hud_final_score_y, 0.0f, 1080.0f,
   "game over: FINAL SCORE top y (units)")
TF(hud_game_over_prompt_delay, 0.0f, 4.0f,
   "game over: seconds before the PLAY AGAIN prompt shows")
TF(hud_game_over_blink_on, 0.0f, 1.0f,
   "game over prompt: shown for this part of each second (0..1)")
TF(hud_game_over_prompt_y, 0.0f, 1080.0f,
   "game over: PLAY AGAIN prompt top y (units)")
TF(hud_storage_name_size, 0.0f, 72.0f,
   "text size of the selected special's name beside the storage slots")
TF(hud_counter_y, 0.0f, 540.0f,
   "height of the wave-event and bonus counters under the top bar")
TF(hud_bonus_line_size, 0.0f, 144.0f,
   "text size of the bonus-stage card lines (hits, bonus)")
TF(hud_banner_sub_size, 0.0f, 128.0f,
   "text size of the line under WAVE n (GET READY, the boss's name)")
TF(hud_final_score_size, 0.0f, 136.0f,
   "text size of FINAL SCORE on the game-over screen")
TF(hud_game_over_prompt_size, 0.0f, 112.0f,
   "text size of the PLAY AGAIN / TITLE prompt")
TF(hud_bottom_mid, 0.0f, 4300.0f,
   "middle of the strip under the ground line (y)")
TF(hud_large_scale, 0.0f, 5.0f,
   "HUD text scale with the LARGE HUD setting")
TF(hud_edge, 0.0f, 160.0f,
   "HUD margin from the left and right edges")
TF(hud_boss_ui_bottom, 0.0f, 760.0f,
   "bottom edge of the boss bar area (y)")
TF(hud_weapon_pip_off_alpha, 0.0f, 1.0f,
   "alpha of a weapon level pip not yet reached (0..1)")
TF(hud_storage_empty_alpha, 0.0f, 1.0f,
   "alpha of an empty special storage slot frame (0..1)")
TF(hud_storage_pulse_base, 0.0f, 2.0f,
   "brightness the selected storage slot frame pulses around (multiplier)")
TF(hud_storage_pulse_amp, 0.0f, 1.0f,
   "how far the selected storage slot frame pulses up and down (multiplier)")
TF(hud_storage_unsel_alpha, 0.0f, 1.0f,
   "alpha of a filled but unselected storage slot frame (0..1)")
TF(hud_storage_icon_bright_sel, 0.0f, 4.0f,
   "brightness of the selected storage slot icon (multiplier)")
TF(hud_storage_icon_bright, 0.0f, 2.0f,
   "brightness of an unselected storage slot icon (multiplier)")
TF(hud_storage_letter_alpha, 0.0f, 1.0f,
   "alpha of an unselected storage slot letter (0..1)")
TF(hud_upgrades_alpha, 0.0f, 1.0f,
   "alpha of the owned upgrade tags (0..1)")
TF(hud_card_unsel_alpha, 0.0f, 1.0f,
   "alpha of an unselected upgrade card (0..1)")
TF(hud_perfect_pulse_base, 0.0f, 2.0f,
   "brightness the PERFECT text pulses around (multiplier)")
TF(hud_perfect_pulse_amp, 0.0f, 1.0f,
   "how far the PERFECT text pulses up and down (multiplier)")
TF(hud_perfect_brightness, 0.0f, 4.0f,
   "extra brightness of the PERFECT text (multiplier)")
TF(hud_walls_pulse_base, 0.0f, 3.0f,
   "brightness the walls upgraded text pulses around (multiplier)")
TF(hud_walls_pulse_amp, 0.0f, 1.0f,
   "how far the walls upgraded text pulses up and down (multiplier)")
TF(hud_walls_text_brightness, 0.0f, 4.0f,
   "brightness of the walls upgraded text (multiplier)")
TF(hud_walls_layout_brightness, 0.0f, 4.0f,
   "brightness of the wall layout name (multiplier)")
TF(hud_walls_twist_brightness, 0.0f, 3.0f,
   "brightness of the wall layout twist line (multiplier)")
TF(hud_boss_bar_frame_pad, 0.0f, 16.0f,
   "gap between the boss bar and its frame")
TF(hud_active_bar_length, 0.0f, 320.0f,
   "length of an active special timer bar")
TF(hud_combo_bar_length, 0.0f, 560.0f,
   "length of the combo timer bar")
