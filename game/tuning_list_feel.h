/* =============================================================================
 * game/tuning_list_feel.h: one part of the game's list of tuned numbers:
 * the feel (shake, hit-stop, music, the space behind the game) and the HUD
 *
 * The list is game/tuning_list.h, which includes this file and says what TF,
 * TI, TFA and TIA mean. It is split into parts only to keep each file a
 * readable size (the size limit is 800 lines). Like the list itself this
 * file has no #pragma once on purpose: it is included several times, each
 * time with the macros defined differently.
 * ============================================================================= */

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
