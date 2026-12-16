import hashlib,json,pathlib,re,struct
root=pathlib.Path(__file__).resolve().parents[1]
src=root/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Source'
text=(src/'RANDOM.C').read_text(errors='replace')
body=text.split('G_randomTable[RANDOM_TABLE_SIZE] = {',1)[1].split('}',1)[0]
values=[int(v,0) for v in re.findall(r'0x[0-9a-fA-F]+|\b\d+\b',body)]
assert len(values)==4096 and all(0<=n<=65535 for n in values)
assert 'G_randomPosition = (G_randomPosition+1) & (RANDOM_TABLE_SIZE-1)' in text
client=(src/'CLIENT.C').read_text(errors='replace')
assert re.search(r'RandomReset\(\)\s*;\s*/\* Reset the sync timer\. \*/\s*SyncTimeSet\(1\)\s*;\s*MapLoad\(placeNumber\)',client)
consumers={}
for p in src.rglob('*.C'):
    calls=[i for i,l in enumerate(p.read_text(errors='replace').splitlines(),1) if re.search(r'\bRandomValue\s*\(',l)]
    if calls: consumers[p.relative_to(src).as_posix()]=calls
report=dict(passed=True,scope='Read-only source census and RNG policy evidence; native source RNG is not implemented by this audit.',entries=len(values),table_uint16_le_sha256=hashlib.sha256(struct.pack('<4096H',*values)).hexdigest(),source_sha256=hashlib.sha256((src/'RANDOM.C').read_bytes()).hexdigest(),first_value_after_reset=values[1],last_before_wrap=values[-1],wrap_value=values[0],consumers=consumers)
(root/'ReviewArtifacts/HalfBacklog-20261216/SourceRngAudit.json').write_text(json.dumps(report,indent=2)+'\n')
print('Source RNG decision evidence: exact4096-word table and map-load reset verified.')
