# Placeholder Assets Inventory — The Charter Clearing v2.0 MVP

All placeholder assets below are **100% self-contained, zero-cost, and royalty-free**. They can be replaced individually later without touching any simulation logic (`UVillageSubsystem`).

## 1. 3D Meshes & Silhouettes (Procedural `/Engine/BasicShapes/`)
Built inside C++ actors so there are zero missing-asset warnings in Shipping builds.

| Asset / Entity | Source File | Current Placeholder | Recommended Final Swap |
| :--- | :--- | :--- | :--- |
| `CharterTree` (Dormant & Bloomed) | `Source/CharterClearing/Private/BuildingActor.cpp` | Stone cylinder dais + bark trunk + bare cones (dormant) / pastel pink & green spheres (bloomed) | Stylized low-poly oak FBX (`< 2,500` tris) with dormant/bloomed material swap |
| `Burrow` | `BuildingActor.cpp` | Domed green turf sphere + round timber door + chimney | Stylized Hobbit-style burrow cottage mesh |
| `CropPlot` | `BuildingActor.cpp` | Soil cube + 4 fence posts + 9 seasonal spheres/cones | Low-poly tilled garden bed with seasonal crop meshes |
| `LumberYard` | `BuildingActor.cpp` | 4 posts + slanted roof + stacked cylinder logs | Timber lean-to shed + log pile + chopping block |
| `Kitchen` | `BuildingActor.cpp` | Cream cottage cube + terracotta cone roof + stone chimney | Cozy stone bakery/oven cottage |
| `Workshop` | `BuildingActor.cpp` | Timber hall + slate roof + workbench | Craft hall + anvil & awning |
| `FestivalStall` | `BuildingActor.cpp` | Counter + 4 posts + striped crimson/cream awning | Detailed wooden market stall |
| Construction Scaffold | `BuildingActor.cpp` | Wooden floor + 4 corner posts + crates | Low-poly scaffolding kit |
| `Bear` / `Fox` / `Owl` Villagers | `Source/CharterClearing/Private/VillagerActor.cpp` | Shared `ACharacter` capsule + distinct sphere/cone silhouettes & colors (`H:130/100/105`, walk speed `0.85/1.25/1.00`) | Shared skeletal rig (`SK_VillagerBase`) with Idle/Walk/Work anims |
| Perimeter Trees | `VillagePresentationManager.cpp` | 24 cone/cylinder pine trees ringing the clearing | Stylized woodland tree cluster foliage |
| Particles (Dust / Harvest / Bloom) | `VillagePresentationManager.cpp` | `UInstancedStaticMeshComponent` sphere bursts & falling blossom petals | Niagara systems (`NS_PlacementDust`, `NS_HarvestPop`, `NS_CharterBloom`) |

## 2. Audio (Synthesized `16-bit 44.1 kHz` Mono `.wav`)
Generated deterministically by `tools/generate_audio_assets.py` into `AudioSource/` and imported into `/Game/Audio/`.

| UE Asset | Source File | Duration | Purpose |
| :--- | :--- | :---: | :--- |
| `/Game/Audio/SFX_UI_Click` | `AudioSource/SFX_UI_Click.wav` | `0.08s` | UI button click |
| `/Game/Audio/SFX_Error_Buzz` | `AudioSource/SFX_Error_Buzz.wav` | `0.18s` | Invalid placement / command |
| `/Game/Audio/SFX_Build_Place` | `AudioSource/SFX_Build_Place.wav` | `0.25s` | Building placement thud |
| `/Game/Audio/SFX_Build_Complete` | `AudioSource/SFX_Build_Complete.wav` | `0.40s` | Construction / upgrade complete chime |
| `/Game/Audio/SFX_Harvest_Pop` | `AudioSource/SFX_Harvest_Pop.wav` | `0.15s` | Resource harvest pop (throttled max 3) |
| `/Game/Audio/SFX_Coin_Chime` | `AudioSource/SFX_Coin_Chime.wav` | `0.30s` | Market trade & festival reward |
| `/Game/Audio/SFX_Season_Bell` | `AudioSource/SFX_Season_Bell.wav` | `1.20s` | Season rollover bell |
| `/Game/Audio/SFX_Charter_Bloom` | `AudioSource/SFX_Charter_Bloom.wav` | `2.50s` | Victory celebration chord |
| `/Game/Audio/MUS_VillageLoop` | `AudioSource/MUS_VillageLoop.wav` | `8.00s` | Cozy pentatonic acoustic loop (looping) |
| `/Game/Audio/AMB_ClearingLoop` | `AudioSource/AMB_ClearingLoop.wav` | `4.00s` | Soft breeze & sparse birds (looping) |

## 3. UI Styling & Theme
All 11 UI screens are built in pure C++ (`Source/CharterClearing/Private/VillageUIWidgets.cpp`) using UE5's bundled `Roboto` font and centralized color constants in `Source/CharterClearing/Public/CharterTheme.h`. Replace icons/borders or wrap in Blueprint subclasses whenever desired.
