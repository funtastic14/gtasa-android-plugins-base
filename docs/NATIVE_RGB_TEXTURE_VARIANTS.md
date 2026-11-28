# Native RGB Vehicle Texture Variants

This document defines the per-model OFF/ON lamp-atlas variant system for VehicleLEDSystem.

## Runtime folder layout

Create these folders under the AML mod directory:

```text
VehicleLEDSystem/
├── native_rgb/
│   └── vehicles.ini
└── textures/
    └── native_rgb/
        ├── vehiclelights128_custom1.png
        ├── vehiclelightson128_custom1.png
        ├── vehiclelights128_custom2.png
        ├── vehiclelightson128_custom2.png
        ├── vehiclelights128_custom3.png
        └── vehiclelightson128_custom3.png
```

## Model-to-group mapping

The INI file maps GTA model IDs to a named texture group. One group can serve multiple models.

```ini
[custom1]
models=585,560,579

[custom2]
models=506,451,541

[custom3]
models=437
```

Group names are case-insensitive and restricted to letters, digits, underscore, and hyphen. A model ID must belong to at most one group. Invalid or duplicate entries are ignored and reported in diagnostics.

## OFF/ON texture pairing

For a group named `custom1`, VLS resolves exactly this pair:

- OFF: `vehiclelights128_custom1.png`
- ON: `vehiclelightson128_custom1.png`

The OFF and ON images are a required pair. If either file is absent, unreadable, or invalid, VLS leaves the vehicle's original textures untouched.

## Texture and UV requirements

- Keep the original atlas dimensions and UV layout. The custom OFF and ON images must match the dimensions of the corresponding source atlas used by the DFF.
- Preserve transparent pixels and alpha edges. Do not crop or rearrange the atlas islands.
- Keep OFF and ON atlases aligned to one another.
- DFF material texture names remain the standard GTA names (or their existing underscore-suffixed variants). The group mapping selects the custom pair; it does not require renaming DFF materials.
- VLS must not edit or overwrite the master TXD.

## Material matching and safety

Only materials whose texture names belong to the native lamp-atlas families are eligible:

- `vehiclelight128`
- `vehiclelights128`
- `vehiclelightson128`

An optional underscore suffix is accepted, for example `vehiclelights128_benson`. Unrelated textures must never be replaced. The ON family maps to the ON image; the singular/plural OFF families map to the OFF image.

The runtime implementation must validate the active model ID and RenderWare clump before applying a mapping, retain original texture references safely, and avoid retaining unvalidated RenderWare pointers across model streaming. Missing custom assets always fail closed to the game's original textures.

## Relationship to dedicated RGB geometry

Texture variants control the lamp atlas artwork (the visual design and alpha mask). Dedicated DFF nodes such as `rgb_light_front`, `rgb_light_front1`, `rgb_light_rear`, and `rgb_light_rear1` control where the VLS RGB overlay is rendered. These are separate systems and must not change one another's geometry or ownership rules.
