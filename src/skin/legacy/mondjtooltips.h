// Fichier genere par mondj/outils-skin/bulles.py : ne pas modifier a la main.
#pragma once

// Bulles d'aide de la skin MonDJ (textes anglais, traduits par res/translations)
#define MONDJ_TOOLTIPS \
    add(QStringLiteral("mondj_help")) << tr("Help bubbles") << tr("Explains the button under the mouse.") << tr("Gray: off. White: on."); \
    add(QStringLiteral("mondj_zoom_out")) << tr("Zoom out") << tr("Shows more of the song in the waveforms."); \
    add(QStringLiteral("mondj_zoom_in")) << tr("Zoom in") << tr("Shows the waveforms in more detail."); \
    add(QStringLiteral("mondj_zoom_reset")) << tr("Normal zoom") << tr("Returns to the default zoom."); \
    add(QStringLiteral("mondj_decks")) << tr("2 / 4 DECKS") << tr("Shows two or four waveforms."); \
    add(QStringLiteral("mondj_rec")) << tr("REC") << tr("Records your mix. Starts when music plays on the MASTER.") << tr("Click again to stop and save."); \
    add(QStringLiteral("mondj_limit")) << tr("LIMIT") << tr("Keeps the MASTER from clipping.") << tr("Click to set the ceiling and compression."); \
    add(QStringLiteral("mondj_cpu")) << tr("CPU") << tr("Shows how hard the computer is working.") << tr("Near the red, the sound may crackle."); \
    add(QStringLiteral("mondj_wave")) << tr("Waveform") << tr("Drag with the mouse to scratch.") << tr("Mouse wheel: zoom."); \
    add(QStringLiteral("mondj_overview")) << tr("Whole song") << tr("Click to jump to that spot."); \
    add(QStringLiteral("mondj_sections")) << tr("Song sections") << tr("Click: go to that section. Drag: swap two sections.") << tr("Right-click: restore the original order."); \
    add(QStringLiteral("mondj_sections_scroll")) << tr("Song sections") << tr("Colored parts, lined up with the waveform."); \
    add(QStringLiteral("mondj_time")) << tr("Time") << tr("Click to switch between elapsed, remaining, or both."); \
    add(QStringLiteral("mondj_bpm")) << tr("BPM") << tr("Current speed of the song."); \
    add(QStringLiteral("mondj_key")) << tr("Key") << tr("Songs in the same or a neighboring key blend well."); \
    add(QStringLiteral("mondj_key_down")) << tr("Key down") << tr("Lowers the key by one semitone. The tempo does not change."); \
    add(QStringLiteral("mondj_key_up")) << tr("Key up") << tr("Raises the key by one semitone. The tempo does not change."); \
    add(QStringLiteral("mondj_grid_earlier")) << tr("Beat grid") << tr("Moves the grid slightly earlier."); \
    add(QStringLiteral("mondj_grid_later")) << tr("Beat grid") << tr("Moves the grid slightly later."); \
    add(QStringLiteral("mondj_grid_slower")) << tr("Beat grid") << tr("Slightly lowers the BPM of the grid."); \
    add(QStringLiteral("mondj_grid_faster")) << tr("Beat grid") << tr("Slightly raises the BPM of the grid."); \
    add(QStringLiteral("mondj_grid_here")) << tr("Beat grid") << tr("Puts a beat right at the playhead."); \
    add(QStringLiteral("mondj_grid_lock")) << tr("Beat grid") << tr("Protects the BPM and the grid from any change."); \
    add(QStringLiteral("mondj_tab_phrases")) << tr("PHRASES") << tr("Shows where each deck is in its current section."); \
    add(QStringLiteral("mondj_tab_effects")) << tr("EFFECTS") << tr("Shows the Beat FX and Color FX of your controller."); \
    add(QStringLiteral("mondj_beatfx")) << tr("BEAT FX") << tr("Selected effect, its length in beats and its channel.") << tr("Everything is set from the controller."); \
    add(QStringLiteral("mondj_pitch_mode")) << tr("PITCH") << tr("PITCH ±: goes up and down.") << tr("PITCH +: only goes up."); \
    add(QStringLiteral("mondj_colorfx")) << tr("COLOR FX") << tr("Effect selected on the controller.") << tr("Turn a channel's COLOR knob to hear it."); \
    add(QStringLiteral("mondj_tempo")) << tr("TEMPO") << tr("Speeds the song up or slows it down."); \
    add(QStringLiteral("mondj_tempo_info")) << tr("Tempo change and range") << tr("On the DDJ, SHIFT + MASTER TEMPO changes the range."); \
    add(QStringLiteral("mondj_keylock")) << tr("KEY LOCK") << tr("Keeps the key when you change the tempo."); \
    add(QStringLiteral("mondj_vinyl")) << tr("VINYL") << tr("On: touching the top of the jog scratches.") << tr("Off: the jog only nudges the tempo."); \
    add(QStringLiteral("mondj_platter")) << tr("Jog") << tr("Shows the needle, the BPM and the current section."); \
    add(QStringLiteral("mondj_quantize")) << tr("QUANTIZE") << tr("Cues, loops and jumps land right on the beat."); \
    add(QStringLiteral("mondj_sync")) << tr("SYNC") << tr("Matches the tempo and beats of the other deck."); \
    add(QStringLiteral("mondj_page_prev")) << tr("Previous page"); \
    add(QStringLiteral("mondj_page_next")) << tr("Next page"); \
    add(QStringLiteral("mondj_pad_mode")) << tr("TRIGGER / TOGGLE") << tr("TRIGGER: the pad works while you hold it.") << tr("TOGGLE: press once for on, again for off."); \
    add(QStringLiteral("mondj_section_jump")) << tr("JUMP") << tr("With QUANTIZE on, a section jump waits for") << tr("the next 1, 4, 16 or 32 beats."); \
    add(QStringLiteral("mondj_edit")) << tr("EDIT") << tr("Opens the beat grid and section editor."); \
    add(QStringLiteral("mondj_hotcue")) << tr("HOT CUE") << tr("Click: set the cue, or jump to it.") << tr("Right-click: delete it."); \
    add(QStringLiteral("mondj_section_pad")) << tr("SECTION") << tr("Jumps to this part of the song."); \
    add(QStringLiteral("mondj_length_less")) << tr("Shorter") << tr("Shortens this effect (in beats)."); \
    add(QStringLiteral("mondj_length_more")) << tr("Longer") << tr("Lengthens this effect (in beats)."); \
    add(QStringLiteral("mondj_fx_echo")) << tr("ECHO") << tr("Repeats the sound on the beat."); \
    add(QStringLiteral("mondj_fx_reverb")) << tr("REVERB") << tr("Makes it sound like a large room."); \
    add(QStringLiteral("mondj_fx_flanger")) << tr("FLANGER") << tr("Rising and falling sweep, like a jet."); \
    add(QStringLiteral("mondj_fx_echoout")) << tr("ECHO OUT") << tr("Cuts the song and lets its echo fade away."); \
    add(QStringLiteral("mondj_fx_roll")) << tr("ROLL") << tr("Repeats a short piece of the song.") << tr("On release, the song is right where it should be."); \
    add(QStringLiteral("mondj_fx_brake")) << tr("BRAKE") << tr("Stops the song instantly."); \
    add(QStringLiteral("mondj_fx_spinback")) << tr("SPINBACK") << tr("Throws the record backwards."); \
    add(QStringLiteral("mondj_fx_reverse")) << tr("REVERSE") << tr("Plays the song backwards."); \
    add(QStringLiteral("mondj_fx_phaser")) << tr("PHASER") << tr("Soft swirling sweep, in time with the beat."); \
    add(QStringLiteral("mondj_fx_vinylbrake")) << tr("VINYL BRAKE") << tr("Slows down to a stop, like a turntable."); \
    add(QStringLiteral("mondj_fx_tremolo")) << tr("TREMOLO") << tr("Makes the volume pulse quickly."); \
    add(QStringLiteral("mondj_fx_lfo")) << tr("FILTER LFO") << tr("Opens and closes a filter in time with the beat."); \
    add(QStringLiteral("mondj_jump_back")) << tr("BEAT JUMP") << tr("Jumps back by this many beats."); \
    add(QStringLiteral("mondj_jump_forward")) << tr("BEAT JUMP") << tr("Jumps ahead by this many beats."); \
    add(QStringLiteral("mondj_stem")) << tr("STEMS") << tr("Mutes this part of the song, or brings it back.") << tr("Works with stem files only."); \
    add(QStringLiteral("mondj_stem_volume")) << tr("STEMS") << tr("Volume of this part of the song."); \
    add(QStringLiteral("mondj_keyboard")) << tr("KEYBOARD") << tr("Plays the hot cue at another pitch.") << tr("Use the pads on the controller."); \
    add(QStringLiteral("mondj_loop_pad")) << tr("BEAT LOOP") << tr("Loops this many beats. Click again to exit."); \
    add(QStringLiteral("mondj_keyshift")) << tr("KEY SHIFT") << tr("Raises the key by this many semitones. 0: original key.") << tr("Use the pads on the controller."); \
    add(QStringLiteral("mondj_vu")) << tr("Channel level") << tr("Keep it out of the red."); \
    add(QStringLiteral("mondj_volume")) << tr("Channel fader") << tr("Volume of this deck in the mix."); \
    add(QStringLiteral("mondj_pfl")) << tr("CUE (headphones)") << tr("Sends this deck to your headphones."); \
    add(QStringLiteral("mondj_gain")) << tr("GAIN") << tr("Sets the level of the song before the fader."); \
    add(QStringLiteral("mondj_high")) << tr("HIGH") << tr("Highs: cymbals and brightness."); \
    add(QStringLiteral("mondj_mid")) << tr("MID") << tr("Mids: voices and melodies."); \
    add(QStringLiteral("mondj_low")) << tr("LOW") << tr("Lows: kick and bass."); \
    add(QStringLiteral("mondj_color")) << tr("COLOR FX") << tr("Amount of the selected Color FX. Center: off."); \
    add(QStringLiteral("mondj_master_vu")) << tr("MASTER") << tr("Level sent to the speakers. Keep it out of the red."); \
    add(QStringLiteral("mondj_crossfader")) << tr("Crossfader") << tr("Blends from one side to the other."); \
    add(QStringLiteral("mondj_play")) << tr("PLAY / PAUSE") << tr("Starts or pauses the song."); \
    add(QStringLiteral("mondj_cue")) << tr("CUE") << tr("Playing: stops and returns to the cue point.") << tr("Paused: sets the cue point.") << tr("On the point: plays while you hold it."); \
    add(QStringLiteral("mondj_loop_half")) << tr("LOOP") << tr("Cuts the loop length in half."); \
    add(QStringLiteral("mondj_loop_double")) << tr("LOOP") << tr("Doubles the loop length."); \
    add(QStringLiteral("mondj_loop")) << tr("LOOP") << tr("Turns the loop on or off.");
