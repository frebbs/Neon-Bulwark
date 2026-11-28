/* =============================================================================
 * game/tuning_list_bosses.h: one part of the game's list of tuned numbers:
 * hazards, wave events, the walls and the bosses
 *
 * The list is game/tuning_list.h, which includes this file and says what TF,
 * TI, TFA and TIA mean. It is split into parts only to keep each file a
 * readable size (the size limit is 800 lines). Like the list itself this
 * file has no #pragma once on purpose: it is included several times, each
 * time with the macros defined differently.
 * ============================================================================= */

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
