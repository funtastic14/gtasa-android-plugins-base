# Strobo Eyes — Custom Iris and Pupil

Strobo Eyes now uses two separate transparent PNG files for each custom eye pair. It no longer loads the old static full-eye PNG or the six-layer `eye_designs/design01` folder format.

## Folder and filenames

Copy the files into:

```text
VehicleLEDSystem/
└── textures/
    └── strobo_eyes/
        └── custom/
            ├── iris1.png
            ├── pupil1.png
            ├── iris2.png
            ├── pupil2.png
            ├── iris3.png
            └── pupil3.png
```

Continue the numbering for additional pairs, up to pair 32. The iris and pupil numbers must match. For example, `iris2.png` is always paired with `pupil2.png`.

## PNG canvas specification

- Recommended canvas: **512 × 512 px** for both files.
- Format: PNG, RGBA, with a genuinely transparent background.
- Put exactly **one iris** in the center of `irisN.png`.
- Put exactly **one pupil** in the center of `pupilN.png`.
- Do not draw a left/right pair in one canvas. VLS duplicates the same single iris/pupil pair for the left and right eye.
- Both files in a pair must use the same canvas dimensions and center alignment.
- Keep the pupil inside the iris alpha area; the engine clips the pupil to the iris.

## ImGui controls

1. Set **Available Iris/Pupil Pairs** to the number of numbered pairs you have prepared.
2. **Manual** selects one pair directly.
3. **Automatic** chooses a pair automatically at the selected interval.
4. **Sequence** plays pair 1, 2, 3, and so on, then repeats.
5. Use **Iris / Pupil Position and Size** to calibrate each layer's size and position.
6. **Iris Tint** and **Pupil Tint** independently adjust their colors.

Missing or invalid pairs do not disable Strobo Eyes; the procedural eye renderer remains as a fallback.

## Eye shapes

The eye silhouette is independent of the custom iris/pupil images: Original / Default / Normal, Round, Sleepy, Angry, and Half-Circle. The same iris/pupil pair can therefore be reused with every shape.

