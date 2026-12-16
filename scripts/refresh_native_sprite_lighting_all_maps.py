"""Thin all30 canonical parent preparation; never promotes map defaults.

Run via -ExecutePythonScript=Scripts/refresh_native_sprite_lighting_all_maps.py.
A DIFFERENT Editor process adds -AASpriteLightingCanonicalVerifyOnly to verify
saved parent bytes, protected world state and unchanged legacy defaults.
"""
from pathlib import Path
import importlib.util
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
spec = importlib.util.spec_from_file_location('aa_all_map_sprite_parents', root / 'Scripts/refresh_native_sprite_lighting.py')
helper = importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)
helper.refresh_sprite_lighting(selector='canonical', report_stem='SpriteLightingCanonicalParents',
    verify_only='-AASpriteLightingCanonicalVerifyOnly' in unreal.SystemLibrary.get_command_line())
