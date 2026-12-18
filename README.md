# Morse Quiz

Practice Morse code by ear with four-choice quizzes, adjustable speed, tone, and group length, plus an optional timer.

**Version:** `1.0.0`. The app plays random Morse groups through the radio's local speaker. It does not request transmission or change the selected channel.

**Target:** UV-K1 or UV-K5 V3 running F4HWN Fusion v7.0.0 (ABI 1 / API 3+). The v7 firmware already includes the larger `CW Trainer` app; Morse Quiz is a separate four-choice listening exercise, not a replacement for that app's keyer and decoder modes.

## Install

1. Download [MorseQuiz-install.zip](https://github.com/superogira/morse-quiz/releases/latest/download/MorseQuiz-install.zip) and extract `MorseQuiz.app`.
2. Connect the radio in normal mode to [UV Studio](https://armel.github.io/uvstudio/) in a Web Serial browser.
3. Choose **Apps → Community → Install a .app**, select `MorseQuiz.app`, and use a free slot. Do not use the firmware flasher.
4. Open **F**, then **7**, select **Morse Quiz**, and press **MENU**.

## Quiz flow

1. On the setup screen, use the radio's navigation keys to select WPM, tone, group length, timer, or **Start Quiz**. Press **MENU** to edit a setting, use the navigation keys to adjust it, then press **MENU** to finish. Select **Start Quiz** and press **MENU** to begin. Press **EXIT** when not editing to leave.
2. The defaults are **20 WPM**, **700 Hz**, **5 characters**, and untimed. WPM is 5–50. Tone is 300–1,000 Hz in 10 Hz steps. Group length is 1–10 characters. Timer is Off or 5 seconds.
3. During **LISTEN**, wait for the group to finish or press **EXIT** to stop without scoring. The answer screen shows four unique choices. Use the radio's navigation keys and press **MENU** to submit, or press `1`–`4` directly. In untimed mode, press `*` to replay the same group.
4. The result shows correct, wrong, or timed out, plus the answer and its Morse. Press **MENU** for another group or **EXIT** for the score. The score screen also shows the WPM and group length used for the quiz. Press **MENU** or **EXIT** to return to setup.

The quiz uses A–Z and 0–9. Timed questions start their five-second deadline when the answer screen is first shown; an answer at or after the deadline is recorded as a timeout. Morse timing uses 1 unit for a dot, 3 for a dash, 1 between elements, and 3 between characters. Each playback waits silently for 60 ms after enabling the speaker, before starting the first dot or dash. This does not change the Morse timing or count against the answer timer.

## Safety and limitations

Audio follows the local-tone path used by F4HWN CW Trainer: the app prepares the tone generator, sets the local alarm audio route, writes the tone register, and restores mute/audio state when playback ends or is cancelled. It does not call TX preparation, PA keying, RF frequency, or transmitter services. This is a software safety design, not an RF certification; test on the exact radio and firmware before regular use.

Settings and scores are session-only. They are not saved across app launches. The original multi-menu Morse program was intentionally reduced: this app does not include a code list, Send Practice, Echo Mode, or a transmitter/keyer.

## Build and test

Requirements: Python 3, GNU Make, a host C compiler, and ARM GNU GCC/binutils.

```sh
make
make test
make BUILD=build-repeat test
cmp build/MorseQuiz.app build-repeat/MorseQuiz.app
```

The build uses the pinned F4HWN v7.0.0 overlay SDK and API level 3. Host tests verify all 36 codes, unique choices at lengths 1–10, local-only audio callbacks, correct Morse timing, wraparound, EXIT cancellation, settings limits, scoring, and the timeout boundary. The linker and package test enforce the 4 KiB overlay and FAP1 CRC. Build and tests pass on the server; this app has not yet been tested on a physical radio.

## License

The app code and scripts are [Apache-2.0](LICENSE). The bundled F4HWN SDK retains its [license](sdk/LICENSE) and [notice](sdk/NOTICE). The local-audio setup is adapted from the Apache-2.0 F4HWN CW Trainer implementation; see the source comments and SDK notice. This project is independent and is not affiliated with Quansheng, F4HWN, or the ITU.
