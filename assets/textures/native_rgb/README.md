# Native RGB custom lamp atlases

Place model-specific OFF/ON PNG pairs in this directory at runtime under:

`VehicleLEDSystem/textures/native_rgb/`

Example filenames:

- `vehiclelights128_custom1.png`
- `vehiclelightson128_custom1.png`

The matching group-to-model configuration belongs in:

`VehicleLEDSystem/native_rgb/vehicles.ini`

See [NATIVE_RGB_TEXTURE_VARIANTS.md](../../../docs/NATIVE_RGB_TEXTURE_VARIANTS.md) for the mapping format and atlas requirements.

Do not rename or replace the master GTA SA TXD. Keep the custom images aligned to the source atlas dimensions and UV layout.
