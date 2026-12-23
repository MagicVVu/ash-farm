"""UE editor Python. Reimport crop definitions without touching Main."""
import csv
from pathlib import Path
import unreal

folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Content/0_/Data"
name = "Plants"
path = folder / (name + ".csv")
with path.open(encoding="utf-8-sig", newline="") as stream:
    rows = list(csv.DictReader(stream))
table = unreal.load_asset("/Game/0_/Data/DT_" + name)
lib = unreal.DataTableFunctionLibrary
assert lib.fill_data_table_from_csv_file(table, str(path))
assert len(rows) == len(lib.get_data_table_row_names(table))
assert set(map(str, lib.get_data_table_row_names(table))) == {r["Name"] for r in rows}
table.get_editor_property("asset_import_data").scripted_add_filename(str(path), 0, name)
assert unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log(f"SEEDLAB_IMPORTED {name} {len(rows)}")
