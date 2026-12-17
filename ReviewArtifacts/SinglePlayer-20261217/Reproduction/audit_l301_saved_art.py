"""Read-only Unreal editor audit. Writes only a JSON report under Saved/AgentWork.
Run: py "F:/lshields/UnrealAA/UnrealAA/Saved/AgentWork/audit_l301_saved_art.py"
No asset refresh/save or material/geometry mutation is performed.
"""
import hashlib
import json
from pathlib import Path
import unreal

project=Path(unreal.Paths.project_dir()).resolve()
files=[project/"Content/Maps/L301.umap"]+sorted((project/"Content/Maps/L301_Assets").rglob("*.uasset"))
def hashes():
    return {str(p.relative_to(project)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
before=hashes()
art=json.loads(unreal.NativeWadArtEditor.describe_world_art("/Game/Maps/L301"))
expected={"FART3":("908AEF48EC611A2CEA1BDBA771D029B5845C179A",256,128),
          "GRASS":("1EA176953106B0FE7C8A2E4699F3865F7D761B2E",64,64),
          "2BACK01":("7E67DE6FC6B142850A85FA50A0A1E6B316B5A6E6",320,200)}
rows=[]
for name,(sha,w,h) in expected.items():
    candidates=[r for r in art["textures"] if r["asset"].rsplit("/",1)[-1].split(".")[0] in ("T_"+name,"T_0_"+name)]
    for r in candidates:
        row=dict(r)
        row["expected_resource"]=name
        row["expected_source_sha1"]=sha
        row["passed"]=(r.get("source_sha1","").upper()==sha and r.get("palette")==1
            and r.get("width")==w and r.get("height")==h
            and bool(r.get("expected_mip_sha1")) and r.get("pixel_sha1")==r.get("expected_mip_sha1"))
        rows.append(row)
    if not candidates:
        rows.append({"expected_resource":name,"passed":False,"error":"No uniquely named saved source texture found; inspect full art report without replacing artist assets."})
world=unreal.EditorLoadingAndSavingUtils.load_map(str(project/"Content/Maps/L301.umap"))
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if world else []
bindings=[]
for a in actors:
    for c in a.get_components_by_class(unreal.PrimitiveComponent):
        for slot in range(c.get_num_materials()):
            m=c.get_material(slot)
            if m and ("FART3" in m.get_path_name() or "2BACK01" in m.get_path_name()):
                bindings.append({"actor":a.get_path_name(),"component":c.get_path_name(),"slot":slot,"material":m.get_path_name()})
after=hashes()
report={"scope":"Read-only saved art provenance/pixel census; not rendered final-color acceptance.",
        "map":"L301","passed":bool(world) and before==after and all(r["passed"] for r in rows),
        "protected_asset_bytes_unchanged":before==after,"asset_sha256":after,
        "target_textures":rows,"actual_component_bindings":bindings,"world_art":art}
out=project/"Saved/AgentWork/L301-SavedArt-ReadOnly.json"
out.write_text(json.dumps(report,indent=2),encoding="utf-8")
unreal.log("L301 saved art read-only audit passed="+str(report["passed"])+" report="+str(out))
