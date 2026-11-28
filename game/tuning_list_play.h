/* =============================================================================
 * game/tuning_list_play.h: one part of the game's list of tuned numbers:
 * the flow of a game, the ship, the formation and how the invaders move and fire
 *
 * The list is game/tuning_list.h, which includes this file and says what TF,
 * TI, TFA and TIA mean. It is split into parts only to keep each file a
 * readable size (the size limit is 800 lines). Like the list itself this
 * file has no #pragma once on purpose: it is included several times, each
 * time with the macros defined differently.
 * ============================================================================= */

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
