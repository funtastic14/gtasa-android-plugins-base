# Strobo Eyes layered folder format

Create one folder per design under:

`VehicleLEDSystem/textures/strobo_eyes/custom_eye1/`

Required transparent RGBA PNGs (all with identical canvas dimensions):

1. `eyeball.png`
2. `iris.png`
3. `pupil.png`
4. `eyelid_upper.png`
5. `eyelid_lower.png`
6. `eyebrows.png`

Optional: `eye_highlight.png`.

Use a common canvas (recommended 1024x1024 or smaller) and preserve alpha.
The loader composites these layers in the listed order when a design is first
loaded. Register the folder ID (for example `custom_eye1`) in the Strobo Eyes
ImGui panel. Gaze/blink are then controlled by the VLS eye animation engine.

Legacy single-image files in `VehicleLEDSystem/textures/<name>.png` and P3
PPM remain supported as a fallback for existing profiles.
