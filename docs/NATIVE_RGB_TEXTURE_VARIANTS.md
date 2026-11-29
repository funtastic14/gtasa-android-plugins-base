# VehicleLights Custom: GTA-native OFF/ON substitution

## Goal
Keep the DFF material texture name and UVs unchanged. DFF continues to use GTA's normal vehiclelights128 texture. VLS supplies custom OFF/ON atlases without editing the master TXD.

## Runtime files
For a group such as custom1:
- textures/native_rgb/vehiclelights128_custom1.png
- textures/native_rgb/vehiclelightson128_custom1.png

Both PNGs must have identical dimensions and exactly match the GTA master vehiclelights128 atlas dimensions. Preserve the original atlas UV layout.

## Native render path
GTA's CVehicleModelInfo::SetEditableMaterials callback identifies lamp materials by comparing their texture pointer with ms_pLightsTexture. It reads the material RGB code (normalizing alpha to zero), selects one of the native per-lamp light flags, and temporarily changes the material texture to ms_pLightsOnTexture when that flag is active. ResetEditableMaterials restores the material after rendering.

VLS hooks the before phase of SetEditableMaterials and the after phase of ResetEditableMaterials. For the selected player vehicle clump only, VLS temporarily redirects materials using the current master OFF texture to the custom OFF texture, and temporarily points GTA's two static light-atlas references at the custom OFF/ON pair. GTA then performs its own native OFF/ON selection and restoration. VLS restores original material textures and master pointers immediately after GTA's reset callback.

This keeps NPC and unrelated vehicle clumps on the original GTA texture pair. DFF texture name, material color, UV coordinates, and master TXD remain unchanged outside the selected vehicle's render.

## Material color codes
GTA compares RGB after setting material alpha to zero, so DFF alpha 255 still matches:
- Rear/other lamp: RGBA(255,175,0,255), #FFFFAF00
- Headlamp: RGBA(0,255,200,255), #FF00FFC8
- Additional lamp category: RGBA(185,255,0,255), #FFB9FF00
- Stoplamp: RGBA(255,60,0,255), #FFFF3C00

The mapping and actual per-side ON/OFF flags remain owned by GTA. VLS does not reinterpret these colors or introduce a separate lamp-state system.

## Safety
- Only the currently selected player vehicle clump is redirected.
- NPC clumps retain original master texture pointers.
- If either custom PNG is missing or any atlas dimensions differ, VLS fails closed to original game textures.
