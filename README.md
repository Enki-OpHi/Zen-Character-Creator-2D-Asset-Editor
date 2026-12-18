# Zen Character Creator 2D — Asset Editor

A modified fork of [Zen Character Creator 2D](https://github.com/robertjayarray/Zen-Character-Creator-2D) (original project by [robertjayarray](https://github.com/robertjayarray)), a C++/Qt tool for 2D character customization.

This fork keeps everything the original does and adds **canvas navigation (zoom and pan)** and an **in-program asset editor**: you can move and resize every asset directly on the character, undo and redo your changes, and save the result back to the asset files.

> This is an unofficial fork. It is not affiliated with or endorsed by the original author. See [Modifications](#modifications-to-the-original-project) for exactly what was changed.

Visit the page 'Releases' to download a ready to use executable of the creator.

## What's new in this fork

- **Canvas navigation, always available:** zoom with the mouse wheel, pan with the arrow keys / WASD, the middle mouse button or Space + drag, and return to the default view with `0`.
- **Edit mode (press `F2`):** click and drag to move the asset under the cursor, hold the click and use the wheel to resize it, nudge it pixel by pixel, restore it, and cycle through the components with `Tab`.
- **Undo / redo:** every click-and-hold is one checkpoint (moving and resizing during the same hold are undone together). A new edit clears whatever could still be redone.
- **Saving:** `Enter` writes the new position to the asset's `pos.zen2dpos` and the new size to `scale.zen2dscale`. A `pos.zen2dpos.bak` backup of the previous position is kept the first time a file is overwritten.
- **Unsaved-changes warning:** leaving edit mode, or closing the program, with unsaved position/size edits asks you to **Save**, **Discard** or **Cancel**. The edit-mode help overlay shows `[UNSAVED]` while changes are pending.
- **Non-recolorable parts show Fill and Outline:** parts set to `ColorSetType::NONE` (in this fork: Head, Eyes and Lips) now draw the Fill image as it is, with the Outline on top. Before, only the Outline was drawn.
- **Layer order:** the default order of the components was rearranged (see [Layer order](#layer-order)).
- **Stability fixes:** several `std::out_of_range` crashes when a component has no asset selected yet (window resize, swapping assets, current-asset lookup) and an uninitialized read in `getRelativePos` when a `pos.zen2dpos` file lacks `x=` or `y=`.

## Controls

Keyboard shortcuts need the character area to have keyboard focus: click on it once. They do not trigger while you are typing in a text box.

### Always available

| Input | Action |
|---|---|
| Mouse wheel over the character area | Zoom in / out (towards the cursor) |
| Arrow keys / `W` `A` `S` `D` | Pan the canvas (hold `Shift` to move faster) |
| Middle mouse button + drag, or `Space` + left drag | Pan the canvas with the mouse |
| `0` or `Home` | Reset zoom and position to the default view |

The mouse wheel over the side lists (component and asset pickers) still scrolls those lists; it only zooms over the character area.

### Edit mode (`F2` turns it on and off)

| Input | Action |
|---|---|
| Click + drag on an asset | Move it |
| Hold the click + mouse wheel | Make it larger / smaller (hold `Shift` for finer steps) |
| `Ctrl` + arrow keys | Move the selected asset 1 px (`Shift`: 10 px) |
| `Tab` / `Shift`+`Tab` | Select the next / previous component |
| `R` | Restore the selected asset to how it was when you selected it |
| `Ctrl`+`Z` | Undo |
| `Ctrl`+`Y` or `Ctrl`+`Shift`+`Z` | Redo |
| `Enter` | Save the position and size of every edited asset |
| `Esc` | Deselect; press it again to leave edit mode |

Positions and sizes are stored **per asset** and per pose, so every asset keeps its own placement.

## Features (from the original project)

### Backend (code / compiling customization)

- Species → Gender → Pose hierarchy, with the types of species, genders and poses set to what your game includes.
- Component types (for example Head, Shirt, Pants, Shoes), customized per species.
- Customizable stylesheets and images for the UI elements.
- Expandable or removable UI elements with few changes (for example add a "middle name" box, or remove "last name").
- Linking of two components for special color needs (for example, changing the color of the Body also changes the color of the Elf Ears).

### Frontend (user-facing)

- Color customization with Qt's `QColorDialog`, based on painting over a white "fill" image to keep colors accurate, with an untouched outline painted over the fill.
- Swap components and assets from a visual interface: click a component, then choose from the list of thumbnails shown next to it.
- First and last name fields.
- Background color or image.
- Save and load characters in a small, human-readable format (`.zen2dx`).
- Render the character to a static PNG.
- Mute / unmute UI sound effects and background music (ignored if no sound files are found).
- Fill pieces ("multicolor") so one image can be recolored in more than one place, for example left and right eye.

## Assets

The program reads its assets from the `Assets` folder **next to the executable**. Images are PNG.

```
Assets/
└── Species/
    └── Human/
        ├── defaultCharacterTemplate.zen2dx      (optional, see "Known issues")
        └── Female/                              (a template can also live here)
            └── Front Facing/                    (pose)
                ├── Hair/                        (component folder)
                │   ├── none/                    (optional "nothing selected" asset)
                │   │   ├── noneFill.png
                │   │   ├── noneOutline.png
                │   │   ├── noneThumbnail.png
                │   │   └── pos.zen2dpos
                │   └── H1/                      (an asset)
                │       ├── H1Fill.png
                │       ├── H1Outline.png
                │       ├── H1Thumbnail.png
                │       ├── pos.zen2dpos
                │       └── scale.zen2dscale     (optional, written by the editor)
                └── Eyes/
                    └── eyesBasic/
                        ├── multicolor/          (optional, one image per recolorable piece)
                        │   ├── eyeLeft.png
                        │   └── eyeRight.png
                        └── ...Fill / Outline / Thumbnail files as above
```

- **Special names:** inside each asset folder, files ending in `Fill`, `Outline` and `Thumbnail` are the ones the program looks for.
- **`none` asset:** if a component has an asset named `none`, it is always placed first in the list. Use it for "the character wears nothing here".
- **`pos.zen2dpos`:** plain text, `x=` on line 1 and `y=` on line 2: the position of the (cropped) image inside the character frame.
- **`scale.zen2dscale` (new):** plain text, a single line `scale=1.0500`. Optional; a missing file means size 1.0. Assets are scaled around the center of their image.
- **Recolorable parts** (`ColorSetType::FILL_WITH_OUTLINE`): the Fill should be a white silhouette. The program paints the chosen color over it and draws the Outline on top.
- **Non-recolorable parts** (`ColorSetType::NONE`): the Fill is drawn as it is (original colors), with the Outline on top. A Fill or an Outline may be omitted.
- **Character frame:** you design every asset on a canvas of one fixed size (the "character frame", `characterFrameSize` in `theme.h`), then crop each image and record its position in `pos.zen2dpos`. This keeps assets aligned and lets you reuse the same coordinates in your game.
- **Templates:** `defaultCharacterTemplate.zen2dx` inside a species/gender folder sets the default character. Templates use the same format as saves.
- **Sound (optional):** sound effects go in `SoundEffects/` next to the executable (`componentSwap.wav`, `assetSwap.wav`, `pickColor.wav`) and background music in `Soundtrack/`.

Everything is plain files, so assets are easy to add, remove or mod.

## Customizing the program (`theme.h`)

Most of the setup lives in `CharacterCreator2d/theme.h`:

- `SpeciesType`, `GenderType`, `PoseType` and `ComponentType` list what your game supports.
- Each species has a map of components. Every entry sets the **display order**, the **folder name**, the **default color**, the **`ColorSetType`** (`FILL_NO_OUTLINE`, `FILL_WITH_OUTLINE` or `NONE`), whether the part has a swap button and a color-picker button, and the UI layout. The comments next to each field explain it.
- Parts set to `ColorSetType::NONE` with the color-picker flag off are not recolorable and have no color button. In this fork that is Head, Eyes and Lips.
- `characterFrameSize` is the size of the character frame described above. Set it to the size of the canvas you draw your assets on.

### Layer order

Higher numbers are drawn on top. `0` is reserved for the background image. This is the default order in this fork (Human and Elf):

| Order | Component |
|---|---|
| 1 | Bottom |
| 2 | Body (Elf: Ears share this level) |
| 3 | Lips |
| 4 | Blush |
| 5 | Chest |
| 6 | Jacket |
| 7 | Neck |
| 8 | Hair |
| 9 | Eyes |
| 10 | Mask |
| 11 | Head |
| 12 | Feet |

A pose can override the order of individual components through `displayOrderZOverrideMap`.

## Building

**Requirements**

- Windows 10 / 11, 64-bit.
- Visual Studio 2019 (MSVC toolset `v142`) with the "Desktop development with C++" workload.
- Qt 5.15.2 for MSVC 2019 64-bit, with the **Qt Multimedia** module (the project uses `core`, `gui`, `multimedia` and `widgets`).
- The **Qt VS Tools** extension for Visual Studio.
- A C++17-capable compiler: the code uses `std::map::try_emplace`. MSVC 2019 builds it with the project's own settings.

**Steps**

1. In Visual Studio, go to *Extensions → Qt VS Tools → Qt Versions* and add your Qt 5.15.2 `msvc2019_64` folder (for example with the name `5.15.2_msvc2019_64`).
2. Open `CharacterCreator2d.sln`. In the project properties, under *Qt Project Settings*, select that Qt version for **both** the Debug and the Release configurations.
3. Build for `x64`.
4. Copy your `Assets` folder (and, optionally, `SoundEffects` and `Soundtrack`) **next to the executable** (`x64\Debug` or `x64\Release`). The program only looks for assets there.

**Sharing a build with people who do not have Qt or Visual Studio**

1. Build the **Release** configuration.
2. In a Qt command prompt, run `windeployqt --release --compiler-runtime "Zen Character Creator 2D.exe"` on the executable. It copies the Qt DLLs it needs.
3. Put the executable, those DLLs, your `Assets` folder and `COPYING.txt` in one ZIP.

The recipient only needs to unzip it and run the executable.

## Known issues

- **The body may not show at startup until a color is picked.** Without a `defaultCharacterTemplate.zen2dx`, the initial assets are not drawn until something forces a redraw. Workaround: create a character you like, save it, and copy the saved `.zen2dx` file to `Assets/Species/<Species>/<Gender>/defaultCharacterTemplate.zen2dx`.
- Only tested on Windows with Visual Studio 2019 and Qt 5.15.2. There is no web version.

## Modifications to the original project

This fork modifies the original Zen Character Creator 2D source code. As required by section 5(a) of the GNU GPL v3, these are the files that were added or changed, and when. The work was done between **13 and 18 December 2026**; the files below were last changed on **18 December 2026**.

| File | Status | Change |
|---|---|---|
| `LayoutEditor.h`, `LayoutEditor.cpp` | **New** | Canvas navigation, edit mode, undo/redo support, selection overlay |
| `GraphicsDisplay.h`, `GraphicsDisplay.cpp` | Modified | Integrates the editor; undo/redo history; saving and discarding of position/size edits; asset size support; Fill + Outline for non-recolorable parts; crash and initialization fixes |
| `theme.h` | Modified | `assetsData` gained `scale` and `layoutDirty` and `relativePos` is no longer `const`; new layer order; Head, Eyes and Lips set as non-recolorable |
| `CharacterCreator2d.cpp` | Modified | Closing the program asks what to do with unsaved position/size edits |
| `CharacterCreator2d.vcxproj`, `CharacterCreator2d.vcxproj.filters` | Modified | Added `LayoutEditor.cpp` / `LayoutEditor.h`; Qt version settings |

Unchanged from the original: `CharacterCreator2d.h`, `CharacterCreator2d.qrc`, `CharacterCreator2d.ui`, `main.cpp`, `PixmapItemAnimatable.h`, `PixmapItemAnimatable.cpp`, `resource.h`, `Resource.rc`.

Modifications by [Enki-OpHi](https://github.com/Enki-OpHi), 2026.

## License

The source code is licensed under the **GNU General Public License v3.0**, the same license as the original project. The full text is in [`COPYING.txt`](COPYING.txt) and at <https://www.gnu.org/licenses/gpl-3.0.html>. Modified and added files remain under the GPL v3.

Qt is used under its own license terms. If you distribute the Qt DLLs with the program, follow Qt's license terms (see <https://www.qt.io/licensing/>).

**Artwork:** the images in `Assets/` are not source code and are **not** automatically covered by the GPL.
**[TODO: state the owner and the license of the artwork in `Assets/` here before publishing.]**

## Credits

- Original program: [Zen Character Creator 2D](https://github.com/robertjayarray/Zen-Character-Creator-2D) by robertjayarray. See also the original's [example build](https://robertjaymyers.github.io/apps/character-creator-2d-prototype.html).
- Built with [Qt](https://www.qt.io/).
