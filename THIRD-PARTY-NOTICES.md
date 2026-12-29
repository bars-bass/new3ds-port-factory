# Third-party notices

The project's own code is under the MIT licence, see [LICENSE](LICENSE). The parts below belong to other people and keep their own licences.

| Part of this repository | Author | Licence |
|---|---|---|
| `ports/gt4`: the patches and the sound mixer, interfaces and helper code adapted from [GT4 Revisited](https://github.com/matt-pulsipher/GT4-revisited) and its engine GT3 Revisited | Matthew Pulsipher and the contributors | MIT, [full text](ports/gt4/LICENSE-GT4-Revisited.txt) |
| `common/win32/lz4.c`, `common/win32/lz4.h` ([LZ4](https://github.com/lz4/lz4)) | Yann Collet | BSD 2-Clause, text at the top of both files |
| `common/third/pl_mpeg.h` ([PL_MPEG](https://github.com/phoboslab/pl_mpeg)) | Dominic Szablewski | MIT |
| `docs/fonts` | The Rounded M+ Project Authors | SIL Open Font License 1.1, [full text](docs/fonts/OFL.txt) |
| `third_party/pocketport-anything`, `third_party/PortPipeline` (git submodules) | Alexispher; GeneralAtrox | MIT, text inside each repository |

## Not covered by our licence

- **The games.** Names, trademarks, artwork and the screenshots in `docs/img` belong to their owners. The MIT licence gives no rights to any game, its code or its data, nor to files built from your copy.
- **Burnout 3, PS Vita port.** The [code by gt5juanpiquer-star](https://github.com/gt5juanpiquer-star/Burnout-3-Takedown-Vita) has no open-source licence and is not included here. Our licence covers only our own files in `ports/burnout3` and gives no rights to the author's code they work with.
- **`ports/burnout3/source/fast.c`.** It re-implements several functions of the game, so no licence is granted for it.
