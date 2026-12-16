"""Read-only original item-art recipe census; no Unreal modules or asset writes.

python scripts/audit_native_item_recipe_availability.py --output <new report.json>
"""
from pathlib import Path
from collections import Counter
import argparse
import json
import struct


def references(path, extension):
    result = {}
    for line in path.read_text().splitlines():
        words = line.split()
        if (len(words) >= 2 and words[0].lower().endswith('.' + extension.lower())
                and words[1].isdigit()):
            result[int(words[1])] = words[0].replace('\\', '/')
    return result


def initial_picture(values):
    if (len(values) < 8 or not 1 <= values[0] <= 65535
            or values[0] > (len(values) - 8) // 4):
        raise ValueError('invalid INF header')
    for index in (1, 2, 3, 4, 6, 7):
        if not -32768 <= values[index] <= 65535:
            raise ValueError('invalid INF word')
    cursor = 8 + values[0] * 4
    first = None
    for stance in range(values[0]):
        at = 8 + stance * 4
        frames = values[at]
        if (not 1 <= frames <= 65535 or frames > (len(values) - cursor) // 4
                or not -32768 <= values[at + 1] <= 65535
                or not 0 <= values[at + 2] <= 2
                or not -1 <= values[at + 3] < values[0]):
            raise ValueError('invalid INF stance')
        start = cursor
        cursor += frames * 4
        for frame in range(frames):
            at = start + frame * 4
            angles = values[at]
            if (angles not in (1, 4, 8) or angles > len(values) - cursor
                    or any(not -32768 <= value <= 65535 for value in values[at + 1:at + 4])):
                raise ValueError('invalid INF frame')
            for angle in range(angles):
                picture = values[cursor]
                cursor += 1
                if not -32768 <= picture <= 32767:
                    raise ValueError('invalid signed picture')
                if stance == frame == angle == 0:
                    first = picture
    if cursor != len(values):
        raise ValueError('trailing INF fields')
    return first


def picture_recipe(art, resource):
    package = art / 'OBJS' / resource
    inf, listing = package.with_suffix('.INF'), package.with_suffix('.FL')
    if not inf.exists():
        raise ValueError('missing INF')
    values = []
    for line in inf.read_text().splitlines():
        number = line.split(';')[0].strip()
        if number:
            values.append(int(number, 16) if number.lower().startswith('0x') else int(number))
    first = initial_picture(values)
    if not listing.exists():
        raise ValueError('missing FL')
    filename = references(listing, 'CPC').get(abs(first))
    if filename is None:
        raise ValueError('missing initial CPC reference')
    cpc = package.parent / filename
    if not cpc.exists():
        raise ValueError('missing CPC')
    data = cpc.read_bytes()
    if len(data) < 4:
        raise ValueError('truncated CPC')
    height, width = struct.unpack_from('<HH', data)
    start = 4 + width * 4
    if width < 1 or not 1 <= height <= 256 or len(data) < start:
        raise ValueError('invalid CPC header')
    for column in range(width):
        offset, top, bottom = struct.unpack_from('<HBB', data, 4 + column * 4)
        if top == bottom == 255:
            continue
        if top > bottom or bottom >= height or offset < start or offset + bottom - top >= len(data):
            raise ValueError('invalid CPC column')
    return cpc.relative_to(art).as_posix(), width, height


def census(project):
    art = project / 'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal'
    resources = references(art / 'OBJS/OBJS.FL', 'RES')
    records = []
    for descriptor in sorted((art / 'INVDESC').glob('DES*.TXT')):
        full_type = int(descriptor.stem[3:])
        row = {'type': full_type}
        try:
            if not (art / 'OBJDESC2' / descriptor.name).exists():
                raise ValueError('missing OBJDESC2')
            resource = resources.get(full_type & 4095)
            if resource is None:
                raise ValueError('missing basic RES mapping')
            picture, width, height = picture_recipe(art, resource)
            color = full_type >> 12
            if color and len((art / 'COLORIZE' / f'COLORT{color:02d}').read_bytes()) != 256:
                raise ValueError('invalid color table')
            row.update(importable=True, picture=picture, width=width, height=height, color=color)
        except (ValueError, FileNotFoundError, IndexError) as error:
            row.update(importable=False, reason=str(error))
        records.append(row)
    return {
        'scope': 'Independent read-only original recipe availability: descriptor, identified description, basic RES, strict INF numeric layout, initial CPC reference/header/column bounds and exact color table. No Unreal/native run or asset mutation.',
        'total_descriptors': len(records),
        'importable': sum(row['importable'] for row in records),
        'rejections': dict(Counter(row['reason'] for row in records if not row['importable'])),
        'records': records,
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    result = census(args.project.resolve())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({key: value for key, value in result.items() if key != 'records'}))
