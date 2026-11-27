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

TSECTION("Walls")
TF(barrier_shift_amp, 0.0f, 560.0f,
   "furthest it goes either side (less if the screen edge is nearer)")
TF(barrier_shift_period, 0.0f, 36.0f,
   "seconds for one full swing there and back")
TF(barrier_shift_margin, 0.0f, 160.0f,
   "walls keep this far from the screen edges")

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
