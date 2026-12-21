"""
Headless UE 5.9 Python script to import all 12 DataSource/DT_*.csv files
into /Game/Data/DT_*.uasset using their matching C++ FTableRowBase structs.

Run via:
UnrealEditor-Cmd.exe CharterClearing.uproject -ExecutePythonScript="D:/The_Charter_Clearing/tools/ue_import_assets.py" -unattended -nopause -NullRHI -nosplash -log
"""
import os
import unreal

REPO_ROOT = r"D:\The_Charter_Clearing"
CSV_DIR = os.path.join(REPO_ROOT, "DataSource")
DEST_PATH = "/Game/Data"

TABLE_DEFS = [
	("DT_Rings", "/Script/CharterClearing.RingRow"),
	("DT_Resources", "/Script/CharterClearing.ResourceRow"),
	("DT_Buildings", "/Script/CharterClearing.BuildingRow"),
	("DT_Recipes", "/Script/CharterClearing.RecipeRow"),
	("DT_RecipeIngredients", "/Script/CharterClearing.RecipeIngredientRow"),
	("DT_Species", "/Script/CharterClearing.SpeciesRow"),
	("DT_Policies", "/Script/CharterClearing.PolicyRow"),
	("DT_Festivals", "/Script/CharterClearing.FestivalRow"),
	("DT_Seasons", "/Script/CharterClearing.SeasonRow"),
	("DT_MarketTrades", "/Script/CharterClearing.MarketTradeRow"),
	("DT_Tiers", "/Script/CharterClearing.TierRow"),
	("DT_Tutorials", "/Script/CharterClearing.TutorialRow"),
]

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
editor_asset_lib = unreal.EditorAssetLibrary

if not editor_asset_lib.does_directory_exist(DEST_PATH):
	editor_asset_lib.make_directory(DEST_PATH)

imported = 0
for name, struct_path in TABLE_DEFS:
	csv_file = os.path.join(CSV_DIR, f"{name}.csv")
	if not os.path.isfile(csv_file):
		unreal.log_error(f"[CharterImport] Missing CSV: {csv_file}")
		continue

	row_struct = unreal.load_object(None, struct_path)
	if not row_struct:
		unreal.log_error(f"[CharterImport] Failed to load row struct: {struct_path}")
		continue

	factory = unreal.CSVImportFactory()
	import_settings = factory.get_editor_property("automated_import_settings")
	import_settings.set_editor_property("import_type", unreal.CSVImportType.ECSV_DATA_TABLE)
	import_settings.set_editor_property("import_row_struct", row_struct)

	task = unreal.AssetImportTask()
	task.set_editor_property("automated", True)
	task.set_editor_property("destination_name", name)
	task.set_editor_property("destination_path", DEST_PATH)
	task.set_editor_property("filename", csv_file)
	task.set_editor_property("replace_existing", True)
	task.set_editor_property("save", True)
	task.set_editor_property("factory", factory)

	asset_tools.import_asset_tasks([task])
	asset_path = f"{DEST_PATH}/{name}"
	if editor_asset_lib.does_asset_exist(asset_path):
		editor_asset_lib.save_asset(asset_path, only_if_is_dirty=False)
		imported += 1
		unreal.log(f"[CharterImport] OK: {asset_path} <- {name}.csv")
	else:
		unreal.log_error(f"[CharterImport] FAILED to import: {asset_path}")

unreal.log(f"[CharterImport] Done: {imported}/{len(TABLE_DEFS)} DataTables imported.")
if imported != len(TABLE_DEFS):
	raise RuntimeError(f"Only {imported}/{len(TABLE_DEFS)} DataTables imported.")
