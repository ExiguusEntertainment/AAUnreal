"""Independent immutable-source census; ordinary Python, no Unreal required.

Run python Scripts/audit_native_authored_sources.py --output <report.json>.
Derives opcode arities from ORIGINAL SCRIPT.C parameter readers, decodes every
stored bytecode instruction (including unreferenced labels), and inventories
all original full-type CREDATA placements/generators. It does not mutate assets.
"""
from pathlib import Path
from collections import Counter
import argparse
import hashlib
import json
import re
import struct


def require(value, message):
    if not value:
        raise ValueError(message)


def campaign(exe):
    names = ['L' + number for quest in range(7) for number in re.findall(
        r'^mapnumber\s*=\s*(\d+)', (exe / f'MAPDESC/QUEST{quest}.INI').read_text(), re.M)]
    require(len(names) == len(set(names)) == 30, 'Expected 30 distinct original campaign maps')
    return names


def things(file):
    raw = file.read_bytes()
    require(len(raw) >= 12, f'Truncated source MAP: {file}')
    magic, count, directory = struct.unpack_from('<4sII', raw)
    require(magic in (b'PWAD', b'IWAD') and directory + 16 * count <= len(raw), f'Invalid source MAP: {file}')
    matches = []
    for index in range(count):
        start, size, key = struct.unpack_from('<II8s', raw, directory + index * 16)
        require(start + size <= len(raw), f'Invalid source lump: {file}')
        if key.rstrip(b'\0') == b'THINGS':
            require(size % 10 == 0, 'Malformed original THINGS')
            matches.append(list(struct.iter_unpack('<hhHHH', raw[start:start + size])))
    require(len(matches) == 1, f'Expected one original THINGS lump: {file}')
    return matches[0]


def strip_comments(text):
    return re.sub(r'/\*.*?\*/|//[^\n]*', '', text, flags=re.S)


def original_opcodes(root):
    text = strip_comments((root / 'Source/SCRIPT.C').read_text())
    table = text[text.index('G_commands['):].split('}', 1)[0]
    names = re.findall(r'\b(NULL|ICommand\w+)\s*,?', table)
    require(len(names) == 66 and names[0] == 'NULL', 'Original opcode dispatch table changed')
    arities = {0: 0}
    for opcode, name in enumerate(names[1:], 1):
        match = re.search(r'static\s+T_word16\s+' + name + r'\s*\([^;]*?\)\s*\{', text, re.S)
        require(match is not None, f'Missing original opcode definition: {name}')
        start, depth = match.end(), 1
        end = start
        while depth:
            depth += (text[end] == '{') - (text[end] == '}')
            end += 1
        arities[opcode] = len(re.findall(r'IScriptGet(?:Any|Variable)\s*\(script,\s*&position\)', text[start:end]))
    return names, arities


def decode_script(path, names, arities):
    raw = path.read_bytes()
    require(len(raw) >= 64, 'Truncated original script header')
    events, places, size = struct.unpack_from('<HHI', raw)
    table = 64 + size + 2 * events
    require(table + 2 * places <= len(raw), 'Truncated original place table')
    offsets = struct.unpack_from('<' + 'H' * places, raw, table)
    labels = {index: offset for index, offset in enumerate(offsets) if offset != 0xffff}
    require(all(offset < size for offset in labels.values()), 'Original place outside bytecode')
    code, position, commands = raw[64:64 + size], 0, []
    while position < size:
        at, opcode = position, code[position]
        position += 1
        require(opcode in arities, f'{path}: unknown source opcode {opcode} at {at}')
        arguments = []
        for _ in range(arities[opcode]):
            require(position < size, 'Truncated original command argument')
            tag, position = code[position], position + 1
            if tag in (0, 1, 2):
                width = 1 << tag
                require(position + width <= size, 'Truncated numeric argument')
                value = int.from_bytes(code[position:position + width], 'little', signed=True)
                position += width
            elif tag == 3:
                require(position < size, 'Truncated string length')
                width, position = code[position], position + 1
                require(position + width <= size, 'Truncated source string')
                value = code[position:position + width].decode('latin1')
                position += width
            elif tag in (4, 5, 6):
                width = 2 if tag == 4 else 1
                require(position + width <= size, 'Truncated variable/event/flag')
                value = {'tag': tag, 'index': int.from_bytes(code[position:position + width], 'little')}
                position += width
            else:
                raise ValueError(f'{path}: unsupported original argument tag {tag} at {at}')
            arguments.append(value)
        commands.append({'offset': at, 'opcode': opcode, 'source_function': names[opcode], 'arguments': arguments})
    starts = {command['offset'] for command in commands}
    require(set(labels.values()) <= starts, 'A stored label points into an argument')
    return {'sha256': hashlib.sha256(raw).hexdigest(), 'labels': labels, 'commands': commands}


def census(project):
    root = project / 'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor'
    exe = root / 'Exe'
    names = campaign(exe)
    logic = strip_comments((root / 'Include/CREDATA.H').read_text())
    types = set(map(int, re.findall(r'\{\s*(\d+)\s*,\s*NAV_LOGIC_', logic)))
    require(len(types) == 76, 'Original CREDATA logic census changed')
    opcode_names, arities = original_opcodes(root)
    maps, scripts, opcodes, packed, generators, effects = {}, {}, Counter(), Counter(), Counter(), Counter()
    for name in names:
        rows = things(exe / f'{name}.MAP')
        creatures = {index: row[3] for index, row in enumerate(rows) if row[3] in types and row[3] >= 1000}
        full = {index: typ for index, typ in creatures.items() if typ >= 4096}
        packed.update(full.values())
        authored_effects = {index: row[3] for index, row in enumerate(rows) if row[3] in (31, 88, 89, 834)}
        effects.update(authored_effects.values())
        generated = []
        gen = exe / f'{name}.GEN'
        if gen.exists():
            for line in gen.read_text().splitlines():
                words = line.split(';', 1)[0].split()
                if words and words[0] == 'G':
                    require(len(words) == 11, f'Malformed original generator: {gen}')
                    generated.append([int(word) for word in words[1:]])
                    generators[int(words[1])] += 1
        source_script = exe / ('S' + name[1:] + '.SRP')
        scripts[name] = decode_script(source_script, opcode_names, arities)
        opcodes.update(command['opcode'] for command in scripts[name]['commands'])
        maps[name] = {'map_sha256': hashlib.sha256((exe / f'{name}.MAP').read_bytes()).hexdigest(),
            'creatures': creatures, 'packed_creatures': full, 'effects': authored_effects, 'generators': generated}
    return {'passed': True, 'scope': 'Immutable source census only; saved actors and runtime rules require separate proof',
        'campaign': names, 'source_logic_types': sorted(types), 'maps': maps, 'scripts': scripts,
        'opcode_counts': dict(sorted(opcodes.items())), 'packed_counts': dict(sorted(packed.items())),
        'generator_type_counts': dict(sorted(generators.items())), 'effect_counts': dict(sorted(effects.items()))}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    result = census(Path(__file__).resolve().parents[1])
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(result, indent=2))
    print(json.dumps({key: result[key] for key in ('passed', 'opcode_counts', 'packed_counts', 'generator_type_counts', 'effect_counts')}, indent=2))
