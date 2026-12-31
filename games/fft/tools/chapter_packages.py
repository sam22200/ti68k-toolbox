#!/usr/bin/env python3
"""Split a built FFT group into one shared core and replaceable chapter groups.

Only the selected output directory is written. No live calculator, save, historical
group or input asset is changed. Chapter specs contain data, never executable code.
"""
import argparse
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re
import struct
import chapter_resources as resources

HERE = Path(__file__).resolve().parents[1]
NAME = re.compile(r'[a-z][a-z0-9]{0,7}\Z')
RESERVED = {'ffcore', 'ffpack', 'ffslot', 'ffcfg', 'ffsave', 'ffsave1', 'ffsave2', 'ffsave3'}
PROGRAMS = {'scene': 1, 'battle': 2, 'deploy': 3}
ACTOR_BANKS = ('ffca', 'ffcb', 'ffcc', 'ffcd', 'ffce', 'ffcf')    # the core's, then the chapter's (common_actors.py)
HEADER, CORE_HEADER = 48, 24


def digest(data):
    return hashlib.sha256(data).hexdigest()


def check(data):
    a = b = 0
    for value in data:
        a = (a + value) % 255
        b = (b + a) % 255
    return b << 8 | a


@dataclass(frozen=True)
class Variable:
    name: str
    kind: int
    attr: int
    payload: bytes
    folder: bytes = b'main\0\0\0\0'

    @property
    def raw(self):
        if self.kind != 0x1c or not self.payload.endswith(b'\0dat\0\xf8'):
            raise ValueError(f'{self.name}: expected a dat bank')
        return self.payload[:-6]

    @property
    def block(self):
        data = struct.pack('>H', len(self.payload)) + self.payload
        return bytes(4) + data + struct.pack('<H', sum(data) & 65535)


def read_group(path):
    data = Path(path).read_bytes()
    if len(data) < 82 or data[:8] != b'**TI89**':
        raise ValueError('Invalid TI-89 group')
    count = struct.unpack_from('<H', data, 58)[0]
    end = 60 + count * 16 + 6
    if end > len(data) or struct.unpack_from('<I', data, end-6)[0] != len(data) or data[end-2:end] != b'\xa5\x5a':
        raise ValueError('Invalid group table/size')
    result = {}
    folder = data[10:18]
    for i in range(count):
        offset, name, kind, attr, _ = struct.unpack_from('<I8sBBH', data, 60+16*i)
        if kind == 0x1f:
            if name != data[10:18] or offset != end or attr:
                raise ValueError('Invalid package folder entry')
            folder = name
            continue
        name = name.rstrip(b'\0').decode('ascii')
        if not NAME.fullmatch(name) or name in result or offset != end or end+8 > len(data):
            raise ValueError('Invalid/duplicate variable or offset')
        size = struct.unpack_from('>H', data, end+4)[0]
        stop = end+8+size
        if stop > len(data) or struct.unpack_from('<H', data, stop-2)[0] != sum(data[end+4:stop-2]) & 65535:
            raise ValueError(f'{name}: invalid length/checksum')
        result[name] = Variable(name, kind, attr, data[end+6:stop-2], folder)
        end = stop
    if end != len(data) or not result:
        raise ValueError('Empty group or trailing data')
    return result


def group_bytes(variables, single=False):
    variables = list(variables)
    if not variables or len({v.name for v in variables}) != len(variables):
        raise ValueError('Empty group or duplicate variable')
    folder = variables[0].folder
    if any(v.folder != folder for v in variables):
        raise ValueError('All packages must use one folder')
    count = len(variables) + (not single)
    offset = 60 + count*16 + 6
    header = bytearray(b'**TI89**\x01\x00' + folder + b'FFT chapter packages'.ljust(40, b'\0'))
    header += struct.pack('<H', count)
    if not single:
        header += struct.pack('<I8sBBH', offset, folder, 0x1f, 0, len(variables))
    blocks = bytearray()
    for v in variables:
        if len(v.payload) > 65520:
            raise ValueError(f'{v.name}: exceeds the AMS variable envelope')
        header += struct.pack('<I8sBBH', offset+len(blocks), v.name.encode(), v.kind, v.attr, 0)
        blocks += v.block
    return bytes(header + struct.pack('<I', offset+len(blocks)) + b'\xa5\x5a' + blocks)


def manifest(name, data, folder):
    data = bytes(data) + struct.pack('>H', check(data))
    return Variable(name, 0x1c, 3, data + b'\0dat\0\xf8', folder)


def dependencies(variables):
    return b''.join(struct.pack('>8sHH', v.name.encode(), len(v.payload), check(v.payload)) for v in variables)


def number(value, low, high, name):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f'{name}: expected {low}..{high}')
    return value


def select(source, names):
    if not names or len(names) > 255 or len(set(names)) != len(names):
        raise ValueError('Variable names must be unique, count 1..255')
    result = []
    for name in names:
        if not NAME.fullmatch(name) or name in RESERVED:
            raise ValueError(f'{name}: reserved/invalid package member')
        if name not in source:
            raise ValueError(f'{name}: missing input variable')
        v = source[name]
        if v.folder != b'main\0\0\0\0':
            raise ValueError(f'{name}: install packages in main')
        if v.attr != (0 if name == 'fftstory' else 3):
            raise ValueError(f'{name}: expected archived member (supervisor stays in RAM)')
        result.append(v)
    return result


def core_package(source, spec):
    if spec['schema'] != 'FFT_CORE_SPEC_1':
        raise ValueError('Unsupported core specification')
    if spec.get('view_format')!='R6-R9':
        raise ValueError('Core specification must declare banded R6-R9 archive colours')
    if spec.get('encounter_format')!='FCD5':
        raise ValueError('Core specification must declare FCD5 encounter source maps')
    if spec.get('ko_actor_format')!='FKO1':
        raise ValueError('Core specification must declare FKO1 optional monster Dead art')
    if spec.get('objective_format')!='FGO1':
        raise ValueError('Core specification must declare FGO1 named encounter objectives')
    if spec.get('checkpoint_version') != 1:
        raise ValueError('Core specification must declare relocation-safe save checkpoints')
    if spec.get('guest_format') != 'FGP1':
        raise ValueError('Core specification must declare persistent FGP1 guests')
    if spec.get('story_choice_format') != 'FCX1':
        raise ValueError('Core specification must declare FCX1 scene choices')
    if (spec.get('world_save_format'),spec.get('breeding_format'),spec.get('egg_art_format'))!=('FSV9','FWB1','FEG2'):
        raise ValueError('Core specification must declare FSV9 world state, FWB1 breeding and FEG2 eggs')
    variables = select(source, spec['variables'])
    if (spec.get('proposition_format'),spec.get('service_format'),spec.get('poach_stock_max'))!=('FPR1/FPE1/FPT1','FSV1',255):
        raise ValueError('Core requires FPR1/FPE1/FPT1, FSV1 services and255 Fur stock')
    if not {'ffpr','ffpe','ffpt'}<=set(spec['variables']):
        raise ValueError('Shared Proposition rules/rewards/prose must belong to core')
    import service_assets
    service_assets.validate(*(source[name].raw for name in ('ffpr','ffpe','ffpt')))
    if 'ffbr' in spec['variables']:
        import bar_assets
        if spec.get('bar_art_format')!='FBR1' or spec.get('rumor_format')!='FRU1':
            raise ValueError('Bar requires FBR1/FRU1 core declaration')
        bar_assets.validate(source['ffbr'].raw,art=True)
    if spec.get('formation_art_format')!='FMA1' or 'ffma' not in source or 'ffma' not in spec['variables']:
        raise ValueError('Core specification must declare shared FMA1 formation art')
    import monster_formation_bank
    monster_formation_bank.validate(source['ffma'].raw)
    # The wide monster bodies are the same bytes for every chapter -- the player may breed
    # any family and deploy it anywhere -- so they belong to the core, not to a chapter.
    if spec.get('body_art_format')!='FMB1':
        raise ValueError('Core specification must declare FMB1 wide monster bodies')
    import monster_body_bank
    banks=[n for n in ('ffmb','ffmc','ffmd')if n in spec['variables']]
    if not banks or banks[0]!='ffmb':
        raise ValueError('Core specification must carry ffmb, then ffmc and ffmd in order')
    for name in banks:
        if name not in source:
            raise ValueError(f'Core specification declares {name}, which is not in the input')
        monster_body_bank.validate(source[name].raw)
    if 'ffme' in spec['variables']:
        import monster_gestures
        monster_gestures.validate(source['ffme'].raw)
    envelope = spec['envelope']
    expected = {}
    for key, name in [('units', 'FFT_CORE_UNIT_MAX'), ('tiles', 'FFT_CORE_TILE_MAX'),
                      ('axis', 'FFT_CORE_AXIS_MAX'), ('layers', 'FFT_CORE_LAYER_MAX')]:
        expected[key] = int(re.search(r'#define\s+'+name+r'\s+(\d+)', (HERE/'core_limits.h').read_text())[1])
    expected['scene_rows'] = int(re.search(r'#define SC_HMAX (\d+)', (HERE/'chapters.h').read_text())[1])
    expected['scene_widths'] = [320,352]
    expected['scene_colors'] = int(re.search(r'#define FFT_CORE_SCENE_MAX (\d+)', (HERE/'core_limits.h').read_text())[1])
    if envelope != expected:
        raise ValueError('Core envelope differs from the compiled headers')
    key = hashlib.sha256(json.dumps(spec, sort_keys=True).encode() + b''.join(
        v.name.encode()+bytes((v.kind, v.attr))+v.payload for v in variables)).digest()[:16]
    # The running supervisor cannot check itself: AMS executes it in place (or from a RAM
    # copy found under the same name) and its startup code writes into that image. The key
    # above still binds its exact bytes to the chapter.
    checked = [v for v in variables if v.name != 'fftstory']
    end = CORE_HEADER+12*len(checked)+2
    meta = manifest('ffcore', b'FKR1'+struct.pack('>HH', end, len(checked))+key+dependencies(checked), variables[0].folder)
    return variables+[meta], key


def chapter_package(source, spec, core_spec, key):
    if spec['schema'] != 'FFT_CHAPTER_SPEC_1':
        raise ValueError('Unsupported chapter specification')
    variables = select(source, spec['variables'])
    if core_spec.get('service_format')=='FSV1' and 'ffsv' not in spec['variables']:
        raise ValueError('Every chapter must replace its FSV1 service-event bindings')
    if any(v.kind!=0x1c or not v.payload.endswith(resources.TRAILER) for v in variables):
        raise ValueError('Chapter packages contain data only; executable code belongs to core')
    if 'ffsv' in spec['variables']:
        import service_assets
        if resources.resolve(source,'ffsv')!=service_assets.bindings(spec):raise ValueError('Service event bindings mismatch')
    if 'ffru' in spec['variables']:
        import bar_assets
        if core_spec.get('rumor_format')!='FRU1' or 'ffbr' not in core_spec['variables']:
            raise ValueError('Rumors require the matching Bar-capable core')
        bar_assets.validate(resources.resolve(source,'ffru'))
        import rumor_rules
        rumor_rules.validate_bank(resources.resolve(source,'ffru'),spec.get('rumor_events',[]))
    for v in variables:
        if re.fullmatch('ffs[0-9]',v.name):
            parsed=resources.scene_parts(source,v.name,True)
            if parsed and any(kind in (6,7) for kind,_,_ in parsed[1]) and core_spec.get('story_choice_format')!='FCX1':
                raise ValueError('Scene decisions require an FCX1-capable core')
    if 'ffgu' in spec['variables']:
        import guest_bank
        if core_spec.get('guest_format') != 'FGP1':
            raise ValueError('Persistent guests require an FGP1-capable core')
        bindings = guest_bank.validate(resources.resolve(source, 'ffgu'), {r['prefix'] for r in spec['routes']})
        for route, (slots, identities) in bindings.items():
            desc = resources.resolve(source, 'ff'+route+'d')
            if len(desc) < 106 or desc[:4] != b'FCD5':
                raise ValueError('Unsupported guest encounter descriptor')
            defs, count = struct.unpack_from('>H', desc, 34)[0], struct.unpack_from('>H', desc, 100)[0]
            if defs < 106 or defs+28*count > len(desc) or any(slot >= count or desc[defs+28*slot+11] != 2 for slot in slots):
                raise ValueError('Persistent guest must bind an imposed TEAM_GUEST actor')
    if 'ffgo' in spec['variables']:
        import objective_bank
        if core_spec.get('objective_format')!='FGO1':
            raise ValueError('Named objectives require an FGO1-capable core')
        objective_bank.validate(resources.resolve(source,'ffgo'), {r['prefix'] for r in spec['routes']})
    if 'ffko' in spec['variables']:
        import monster_ko_bank
        if core_spec.get('ko_actor_format')!='FKO1':
            raise ValueError('Monster Dead art requires an FKO1-capable core')
        monster_ko_bank.validate(resources.resolve(source,'ffko'))
        total=sum(struct.unpack_from('>H',resources.resolve(source,n))[0]
                  for n in ACTOR_BANKS if n in core_spec['variables'] or n in spec['variables'])
        if total>=32768-256:
            raise ValueError('Actor frames collide with reserved monster KO cache keys')
    for v in variables:
        if re.fullmatch(r'ff[a-z0-9]v[0-3]',v.name):
            raw=resources.resolve(source,v.name)
            import extract
            extract.view_info(raw,core_spec['envelope']['scene_rows'],core_spec['envelope']['scene_colors'])
    if set(spec['variables']) & set(core_spec['variables']):
        raise ValueError('Chapter duplicates shared core variables')
    if any(v.kind != 0x1c or v.name.endswith('core') for v in variables):
        raise ValueError('Chapters contain data only')
    common = [n for n in ACTOR_BANKS if n in core_spec['variables']]
    actor = [n for n in ACTOR_BANKS if n in spec['variables']]
    if not actor or common + actor != list(ACTOR_BANKS[:len(common)+len(actor)]):
        raise ValueError("The chapter's actor-frame banks must follow the core's without a gap (actors.h)")
    if spec.get('world_map') and 'ffwm' not in spec['variables']:
        raise ValueError('World-map continuation requires ffwm')
    pack_id = number(spec['id'], 0, 65534, 'id')
    routes = bytearray()
    bands, prefixes = set(), set()
    route_won = {}
    if not 1 <= len(spec['routes']) <= 254 or len(spec['steps']) > 255:
        raise ValueError('Invalid route/step count')
    for route in spec['routes']:
        band = number(route['band'], 1, 254, 'route band')
        prefix = route['prefix']
        if not re.fullmatch('[a-z0-9]', prefix) or prefix == 'c' or band in bands or prefix in prefixes:
            raise ValueError('Duplicate/invalid route')
        bands.add(band); prefixes.add(prefix)
        routes += bytes((band, ord(prefix), 0, 0))
        for suffix in ('v0', 'v1', 'v2', 'v3', 'a', 'i', 'd'):
            if 'ff'+prefix+suffix in core_spec['variables']:
                raise ValueError('Encounter names collide with shared core variables')
            if suffix[0] != 'v' and 'ff'+prefix+suffix not in spec['variables']:
                raise ValueError(f'Route {band}: missing ff{prefix}{suffix}')
        kept = [r for r in range(4) if 'ff'+prefix+'v'+str(r) in spec['variables']]   # a view not kept is
        if not kept:                                                                  # not shipped (the camera
            raise ValueError(f'Route {band}: no view ff{prefix}v0..3')               # skips it: fft.c view_next)
        desc = resources.resolve(source,'ff'+prefix+'d',set(spec['variables'])|set(core_spec['variables']))
        if len(desc) < 106 or desc[:4] != b'FCD5':
            raise ValueError('Unsupported encounter descriptor')
        words = struct.unpack_from('>53H', desc)
        route_won[band] = words[44]
        if words[52]&255>127 and words[52]&255!=255:   # (the high byte: the weather)
            raise ValueError('Encounter source_map: expected0..127 or255')
        if words[42] and 'ff'+prefix+'st' not in spec['variables']:
            raise ValueError('Scripted encounter requires its story bank')
        e = core_spec['envelope']
        if not (1 <= words[50] <= e['units'] and 1 <= words[9] <= e['axis'] and
                1 <= words[10] <= e['axis'] and words[9]*words[10] <= e['tiles'] and
                1 <= words[13] <= e['scene_rows']):
            raise ValueError('Encounter exceeds the core envelope; regenerate/adapt content')
        views=[extract.view_info(resources.resolve(source,'ff'+prefix+'v'+str(r)),e['scene_rows'],e['scene_colors']) for r in kept]
        if any(v['rows']!=words[13] or v['row_bytes']!=views[0]['row_bytes'] for v in views):
            raise ValueError('Encounter views disagree on rows/stride or descriptor height')
    steps = bytearray()
    for step in spec['steps']:
        op = PROGRAMS[step['program']]
        if op == 3 and 'ffflow' not in spec['variables']:
            raise ValueError('Deployment requires chapter flow data')
        arg = number(step['argument'], 0, 25499, 'step argument')
        if op == 1 and arg > 15:              # a story among others in ffsa, ffsb... (scenes.py CHAPTER)
            bank = 'ffs' + chr(96 + (arg >> 4))
            raw = resources.resolve(source, bank) if arg < 256 and bank in spec['variables'] else b''
            if raw[:4] != b'FSCN' or arg % 16 >= resources.word(raw, 4):
                raise ValueError('Step refers to an unavailable scene')
        elif (op == 1 and (arg > 9 or 'ffs'+str(arg) not in spec['variables'])) or (op != 1 and arg//100 not in bands):
            raise ValueError('Step refers to an unavailable scene/encounter')
        # byte 1: bit 0 offers the Save screen after the step completes (FFT's occasional
        # prompt between battles); the player's slots are written nowhere else.
        prompt = step.get('save_prompt', False)
        if type(prompt) is not bool:
            raise ValueError('save_prompt: expected true/false')
        if prompt and core_spec.get('checkpoint_version') != 1:
            raise ValueError('Save prompts require the corrected checkpoint core')
        skip_flag = number(step.get('skip_flag', 0), 0, 256, 'skip flag')
        if op == 2:
            if prompt and not skip_flag:
                raise ValueError('Battle save_prompt requires a persisted skip_flag')
            if skip_flag and skip_flag != route_won[arg//100]:
                raise ValueError('Battle skip_flag must match its descriptor WON flag')
        # bit 1: the first step of a chain the player starts from the world map (pack_story.h)
        from_map = step.get('from_map', False)
        if type(from_map) is not bool or from_map and not (spec.get('world_map') and skip_flag):
            raise ValueError('from_map: true/false; it needs the world map and a skip_flag')
        steps += struct.pack('>BBHHBB', op, int(prompt) | 2 * int(from_map), arg,
                             skip_flag,
                             number(step.get('skip_flow', 0), 0, 255, 'skip flow'), 0)
    allowed=set(spec['variables'])|set(core_spec['variables'])
    for v in variables:
        raw=resources.resolve(source,v.name,allowed)
        if raw[:4]==b'FSC2':
            pool=raw[12:20].rstrip(b'\0').decode('ascii')
            if pool not in allowed or resources.resolve(source,pool,allowed)[:4]!=b'FSP1':
                raise ValueError('Scene refers to an unavailable resource pool')
    if core_spec.get('route_format')=='FRP1':      # a route's seven banks in one or two variables
        variables=resources.route_containers(variables,spec,set(core_spec['variables']))
    d = dependencies(variables)
    step_at, dep_at = HEADER+len(routes), HEADER+len(routes)+len(steps)
    data = b'FKP1'+struct.pack('>HH', dep_at+len(d)+2, pack_id)+key
    data += struct.pack('>12H', number(spec.get('requires_flag', 0), 0, 256, 'prerequisite'),
                        number(spec.get('completion_flag', 0), 0, 256, 'completion'),
                        number(spec.get('next', 65535), 0, 65535, 'next'), len(bands), len(spec['steps']), len(variables),
                        HEADER, step_at, dep_at, int(spec.get('world_map', False)),
                        number(spec.get('previous', 65535), 0, 65535, 'previous'), 0)
    meta = manifest('ffpack', data+routes+steps+d, variables[0].folder)
    return variables+[meta]


def details(variables, filename):
    data = group_bytes(variables)
    return dict(file=filename, bytes=len(data), sha256=digest(data),
                stored_variable_bytes=sum(len(v.payload)+2 for v in variables),
                variables=[dict(name=v.name, type=v.kind, attr=v.attr, bytes=len(v.payload), sha256=digest(v.payload)) for v in variables])


def same_actors(core_path, directories):
    """A chapter's tables number their frames after the core's banks: those they were built
    with (beside them in `directories`) must be the installed core's."""
    installed = read_group(core_path)
    for name in ACTOR_BANKS:
        if name in installed:
            for path in (d/(name+'.89y') for d in directories):
                if path.exists() and read_group(path)[name] != installed[name]:
                    raise ValueError(f"{name}: the installed core's actor frames are not those this chapter was built with")


def reuse_core(source, core_path, spec):
    installed = read_group(core_path)
    if set(installed) != set(spec['variables']) | {'ffcore'}:
        raise ValueError('Installed core membership differs from its specification')
    content = {n:v for n,v in installed.items() if n != 'ffcore'}
    rebuilt, _ = core_package(content, spec)
    if rebuilt[-1] != installed['ffcore']:
        raise ValueError('Installed core metadata/content mismatch')
    for name in set(source) & set(content):
        if source[name] != content[name]:
            raise ValueError(f'{name}: chapter input attempts to replace installed core')
    merged={**content, **source}
    normalized=resources.shared_contours(merged)
    if any(normalized[n]!=v for n,v in content.items()):
        raise ValueError('Installed core predates shared resources; rebuild the core once')
    return merged


def chapter_files(directories, specs):
    source = {}
    pending=sorted({n for s in specs for n in s['variables']})
    while pending:
        name=pending.pop(0)
        if name in source:continue
        if not NAME.fullmatch(name) or name in RESERVED:
            raise ValueError('Invalid chapter variable')
        for folder in directories:
            path = folder/(name+'.89y')
            if path.exists():
                entries = read_group(path)
                if set(entries) != {name}:
                    raise ValueError(f'{path}: file and internal variable name disagree')
                if name in source and source[name] != entries[name]:
                    raise ValueError(f'{name}: conflicting data directories')
                source[name] = entries[name]
        if name not in source:
            raise ValueError(f'{name}: missing built chapter data')
        raw=source[name].raw
        if raw[:4]==b'FRF1' and len(raw)==16:
            pending.append(raw[4:12].rstrip(b'\0').decode('ascii'))
        elif raw[:4]==b'FSC2':
            pending.append(raw[12:20].rstrip(b'\0').decode('ascii'))
    return source


# The archivable ceiling measured on a clean Titanium through EM_survey
# (experiments/archfree, ti68k-c-patterns.md), and the measured per-variable
# archive header. TI's 2.7 MB is allExceptBaseCode and is not archivable.
ARCHIVE_CEILING = 2555826
ARCHIVE_PER_VARIABLE = 23


def build(source, core_spec, chapters, out, budget=ARCHIVE_CEILING, reserve=128*1024, allow_unused=False):
    # A built chapter repacked (reuse_core): its route containers back as their banks
    source={v.name:v for v in resources.route_banks(list(source.values()))}
    original=source
    source=resources.shared_contours(source)
    core, key = core_package(source, core_spec)
    packs = []
    ids = set()
    used = set(core_spec['variables'])
    for spec in chapters:
        if spec['id'] in ids:
            raise ValueError('Duplicate chapter ID')
        ids.add(spec['id']); used.update(spec['variables'])
        prepared,names=resources.prepare_chapter(source,spec,core_spec['variables'])
        # Preserve authored ordering; generated scene pools belong to the pack.
        optimized={**spec,'variables':[n for n in spec['variables'] if n in names]+
                   sorted(names-set(spec['variables']))}
        used.update(names)
        packs.append((optimized, chapter_package(prepared, optimized, core_spec, key)))
    used.update(n for n in source if re.fullmatch('ffsp[0-9]?',n))
    if not packs:
        raise ValueError('At least one chapter specification is required')
    if not allow_unused and set(source)-used:
        raise ValueError('Unassigned input variables: '+', '.join(sorted(set(source)-used)))
    if set(source) & RESERVED:
        raise ValueError('Input group contains save/configuration or package metadata')
    report = dict(schema='FFT_CHAPTER_PACKAGES_1', core_key=key.hex(),
                  planning_budget_bytes=budget, reserved_bytes=reserve,
                  caveat=f'Serialized bytes plus size words plus the measured {ARCHIVE_PER_VARIABLE}-byte archive header per archived variable. The budget is the measured empty-Titanium ceiling; other installed programs are not measured. Unarchived variables cost RAM, not archive. RAM is a separate constraint.',
                  envelope=core_spec['envelope'], core=details(core, 'fft-core.89g'), chapters=[])
    for spec, variables in packs:
        row = details(variables, f"chapter-{spec['id']:02d}.89g")
        row.update(id=spec['id'], title=spec['title'], complete=spec.get('complete', False))
        row['installed_with_core_bytes'] = row['stored_variable_bytes']+report['core']['stored_variable_bytes']
        # What the ARCHIVE actually holds: unarchived variables (attr 0) live in RAM.
        # Measured on hardware: payload + AMS size word + a 22.3-byte header each.
        archived = [v for v in row['variables']+report['core']['variables'] if v['attr']]
        row['installed_archive_bytes'] = sum(v['bytes']+2+ARCHIVE_PER_VARIABLE for v in archived)
        row['unarchived_ram_bytes'] = sum(
            v['bytes']+2 for v in row['variables']+report['core']['variables'] if not v['attr'])
        row['budget_headroom_after_reserve'] = budget-reserve-row['installed_archive_bytes']
        if row['budget_headroom_after_reserve'] < 0:
            raise ValueError(f"Chapter {spec['id']} exceeds the selected installation budget")
        report['chapters'].append(row)
    resource_report=dict(core=resources.audit(core,original),chapters=[
        dict(id=spec['id'],**resources.audit(variables,original)) for spec,variables in packs])
    for _,variables in packs:resources.audit(core+variables,original)
    out = Path(out); out.mkdir(parents=True, exist_ok=True)
    (out/'fft-core.89g').write_bytes(group_bytes(core))
    (out/'core-variables.txt').write_text('\n'.join(v.name for v in core)+'\n')
    for (spec, variables), row in zip(packs, report['chapters']):
        (out/row['file']).write_bytes(group_bytes(variables))
        (out/f"chapter-{spec['id']:02d}-variables.txt").write_text('\n'.join(v.name for v in variables)+'\n')
    (out/'INSTALL.md').write_text(
        '# FFT core and chapter installation\n\n'
        '**TI-89 Titanium with HW3Patch required.** Send `hw3patch.89z` (HW3Patch 1.03 by Kevin Kofler, '
        'distributed separately) and run `hw3patch()` once; the battle runs code from RAM, and '
        '`fftstory()` refuses to start without the patch. Reinstalling AMS removes it. '
        'The TI-89 HW2 is not supported.\n\n'
        'Install `fft-core.89g` once, then exactly one `chapter-NN.89g`, in `main`. '
        'Run `fftstory()`. Keep the archive attributes in the groups; only the small supervisor stays in RAM.\n\n'
        'To change chapters, exit to HOME. Keep the core and all saves. Remove only the '
        'variables in the previous `chapter-NN-variables.txt`, then send the next chapter group. '
        'This replaces `ffpack` and any reused content-bank names. Run `fftstory()` and Continue.\n\n'
        '**Always preserve** `ffsave`, `ffsave1`, `ffsave2`, `ffsave3`, `ffslot` and `ffcfg`. '
        'They belong to neither installation group. A missing or mismatched pack stops before gameplay. '
        'Install the requested pack; no save conversion is required.\n\n'
        'Install a core and chapters with the same core key from `packages.json`. '
        '`source.89g` is a build intermediate, not an installation group. '
        'The supplied Chapter I pack is the existing Orbonne/Academy/Gariland pilot, not a complete chapter.\n\n'
        'Storage figures include the measured archive header per variable and a reserve. '
        'The budget is the archivable ceiling measured on an empty Titanium; run '
        '`experiments/archfree/` on the target calculator for its actual free archive.\n')
    (out/'packages.json').write_text(json.dumps(report, indent=2)+'\n')
    (out/'resources.json').write_text(json.dumps(resource_report,indent=2)+'\n')
    return report, core, packs


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input', type=Path, help='fresh source group')
    ap.add_argument('--reuse-core', type=Path, help='existing fft-core.89g; no compiler is invoked')
    ap.add_argument('--data-dir', type=Path, action='append', help='with --reuse-core, read only chapter members from built .89y files')
    ap.add_argument('--core', type=Path, default=HERE/'campaign/packages/core.json')
    ap.add_argument('--chapter', type=Path, action='append', help='repeat for each authored chapter')
    ap.add_argument('--out', type=Path, default=HERE/'campaign/x/packages')
    ap.add_argument('--combined', type=Path, help='optional legacy all-in-one output for the first chapter')
    ap.add_argument('--budget', type=int, default=ARCHIVE_CEILING)
    ap.add_argument('--reserve', type=int, default=128*1024)
    args = ap.parse_args()
    if args.reserve < 0 or args.budget <= args.reserve:
        ap.error('Budget must exceed the nonnegative reserve')
    specs = [json.loads(p.read_text()) for p in (args.chapter or [HERE/'campaign/packages/chapter-01.json'])]
    try:
        if bool(args.input) == bool(args.data_dir) or (args.data_dir and not args.reuse_core):
            raise ValueError('Use --input, or --reuse-core with --data-dir')
        core_spec = json.loads(args.core.read_text())
        source = read_group(args.input) if args.input else chapter_files(args.data_dir, specs)
        if args.reuse_core:
            same_actors(args.reuse_core, args.data_dir)
            source = reuse_core(source, args.reuse_core, core_spec)
        report, core, packs = build(source, core_spec, specs,
                                    args.out, args.budget, args.reserve)
        if args.combined:
            args.combined.parent.mkdir(parents=True, exist_ok=True)
            args.combined.write_bytes(group_bytes(core+packs[0][1]))
    except (ValueError, KeyError) as error:
        ap.error(str(error))
    print(f"Core: {report['core']['bytes']} transport bytes")
    for pack in report['chapters']:
        print(f"Chapter {pack['id']}: {pack['bytes']} transport bytes; core+chapter {pack['installed_with_core_bytes']} stored bytes; {pack['budget_headroom_after_reserve']} planning bytes after reserve")
    print('Packages:', args.out)


if __name__ == '__main__':
    main()
