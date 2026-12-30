# Third-party notices

OwnPlayer itself is licensed under [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE), at your
option. It includes the work of others, under their own licences:

| Work | Where | Licence |
|---|---|---|
| [Blood](https://github.com/anomalyco/blood) standard library and packages, © 2026 Anomaly | Compiled into the app | MIT; its own third-party notices ship with it |
| [miniaudio](https://miniaud.io) 0.11.23, © 2025 David Reid | `vendor/miniaudio/`, compiled into the app; a few multiplications are widened to 64 bits for code scanning | Public domain or MIT-0; text at the end of `miniaudio.h` |
| [CLMR](https://github.com/Spijkervet/CLMR) music model, © Janne Spijkervet | `assets/clmr-mtt-v1.onnx`, converted to ONNX | Apache-2.0, in `assets/CLMR-LICENSE.txt` |
| [ONNX Runtime](https://onnxruntime.ai) 1.23.2 C headers, © Microsoft Corporation | `vendor/onnxruntime/`, compiled into the app | MIT, in `vendor/onnxruntime/LICENSE` |
| [wgpu-native](https://github.com/gfx-rs/wgpu-native) 29.0.0.0 and the crates in it | Linux packages only | MIT or Apache-2.0, and others listed in `package/licenses/wgpu-native.txt` |

The downloads carry all of these texts: in `Contents/Resources/licenses` inside `OwnPlayer.app`,
and in `share/doc/ownplayer` in the Linux packages.

If you turn on the timing of lyrics or the larger model for the sound map, OwnPlayer downloads more
works. They are not part of its own downloads:

- for both, the [ONNX Runtime](https://github.com/microsoft/onnxruntime) 1.23.2 library, MIT;
- for the sound map, LAION's [CLAP](https://huggingface.co/laion/larger_clap_music_and_speech) model for
  music and speech, Apache-2.0, as converted by [Xenova](https://huggingface.co/Xenova/larger_clap_music_and_speech);
- for lyrics, Meta's [Omnilingual ASR](https://github.com/facebookresearch/omnilingual-asr) model, Apache-2.0,
  as converted by [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx).

ffmpeg, curl, tar and sqlite3 are separate programs that OwnPlayer runs if they are installed. It
does not include them.
