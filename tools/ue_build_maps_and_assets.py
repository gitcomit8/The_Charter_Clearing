"""
Headless UE 5.9 Python script to:
1. Import all 10 synthesized AudioSource/*.wav files into /Game/Audio/
2. Create /Game/Maps/L_MainMenu (clean camera/GameMode level that launches Main Menu UI)
3. Populate /Game/Maps/L_Village with cozy directional light, skylight, sky atmosphere,
   exponential height fog, NavMeshBoundsVolume (R=3200cm), PlayerStart, and AVillagePresentationManager.

Note: Keeps Lumen, Ray Tracing, Substrate, and Nanite enabled per project settings.
"""
import os
import unreal

REPO_ROOT = r"D:\The_Charter_Clearing"
AUDIO_SRC = os.path.join(REPO_ROOT, "AudioSource")
AUDIO_DEST = "/Game/Audio"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# 1. Import all .wav audio assets
if not editor_asset_lib.does_directory_exist(AUDIO_DEST):
	editor_asset_lib.make_directory(AUDIO_DEST)

wav_files = sorted(f for f in os.listdir(AUDIO_SRC) if f.lower().endswith(".wav"))
imported_audio = 0
for wf in wav_files:
	full_path = os.path.join(AUDIO_SRC, wf)
	name = os.path.splitext(wf)[0]
	task = unreal.AssetImportTask()
	task.set_editor_property("automated", True)
	task.set_editor_property("destination_name", name)
	task.set_editor_property("destination_path", AUDIO_DEST)
	task.set_editor_property("filename", full_path)
	task.set_editor_property("replace_existing", True)
	task.set_editor_property("save", True)
	asset_tools.import_asset_tasks([task])
	asset_path = f"{AUDIO_DEST}/{name}"
	if editor_asset_lib.does_asset_exist(asset_path):
		# Mark looping music & ambience
		if name.startswith("MUS_") or name.startswith("AMB_"):
			sw = editor_asset_lib.load_asset(asset_path)
			if sw:
				sw.set_editor_property("looping", True)
		editor_asset_lib.save_asset(asset_path, only_if_is_dirty=False)
		imported_audio += 1
		unreal.log(f"[CharterMaps] Imported audio: {asset_path}")
	else:
		unreal.log_error(f"[CharterMaps] Failed to import audio: {asset_path}")

unreal.log(f"[CharterMaps] Audio imported: {imported_audio}/{len(wav_files)}")


def populate_lighting():
	sun = actor_sub.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1200), unreal.Rotator(-42, 35, 0))
	if sun:
		sun.set_actor_label("SunLight")
		lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
		if lc:
			lc.set_editor_property("intensity", 4.5)
			lc.set_editor_property("atmosphere_sun_light", True)
			lc.set_editor_property("light_color", unreal.Color(255, 240, 210, 255))

	sky = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 600), unreal.Rotator(0, 0, 0))
	if sky:
		sky.set_actor_label("VillageSkyLight")
		slc = sky.get_component_by_class(unreal.SkyLightComponent)
		if slc:
			slc.set_editor_property("intensity", 1.2)
			slc.set_editor_property("real_time_capture", True)

	atmo = actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
	if atmo:
		atmo.set_actor_label("VillageSkyAtmosphere")

	fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 150), unreal.Rotator(0, 0, 0))
	if fog:
		fog.set_actor_label("CozyFog")
		fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
		if fc:
			fc.set_editor_property("fog_density", 0.004)


# 2. Build L_MainMenu (skip if exists)
main_menu_path = "/Game/Maps/L_MainMenu"
if not editor_asset_lib.does_asset_exist(main_menu_path):
	if level_sub.new_level(main_menu_path):
		populate_lighting()
		pm_cls = unreal.load_class(None, "/Script/CharterClearing.VillagePresentationManager")
		if pm_cls:
			pm = actor_sub.spawn_actor_from_class(pm_cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
			if pm:
				pm.set_actor_label("VillagePresentationManager")
		level_sub.save_current_level()
		unreal.log(f"[CharterMaps] Saved {main_menu_path}")

# 3. Populate existing L_Village (idempotent — loads existing map and adds missing actors)
village_path = "/Game/Maps/L_Village"
opened = level_sub.load_level(village_path) if editor_asset_lib.does_asset_exist(village_path) else level_sub.new_level(village_path)
if opened:
	existing_labels = {a.get_actor_label() for a in actor_sub.get_all_level_actors()}
	if "SunLight" not in existing_labels:
		populate_lighting()

	if "VillagePresentationManager" not in existing_labels:
		pm_cls = unreal.load_class(None, "/Script/CharterClearing.VillagePresentationManager")
		if pm_cls:
			pm = actor_sub.spawn_actor_from_class(pm_cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
			if pm:
				pm.set_actor_label("VillagePresentationManager")

	if "ClearingNavBounds" not in existing_labels:
		nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 100), unreal.Rotator(0, 0, 0))
		if nav:
			nav.set_actor_label("ClearingNavBounds")
			nav.set_actor_scale3d(unreal.Vector(32.0, 32.0, 4.0))

	if "VillageOrbitStart" not in existing_labels:
		ps = actor_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
		if ps:
			ps.set_actor_label("VillageOrbitStart")

	level_sub.save_current_level()
	unreal.log(f"[CharterMaps] Saved {village_path}")

unreal.log("[CharterMaps] Completed map & audio setup.")
