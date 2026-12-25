#!/usr/bin/env python3
"""The shared shader lists: one per game and build, games/<game>/shader_list.tsv (a second build's: the file game.json "builds" names, e.g. shader_list-nxnative.tsv), holding the shaders and Metal pipelines players have met, so a new install builds them
before its first frame instead of stuttering while it plays. Each list belongs to one game AND the engine its app is built with (its header says which):
a key from another game or engine version is refused, so lists never mix. Rows are identifiers only, never game data:
S<TAB>shader key<TAB>stage / C<TAB>compute shader key / R<TAB>render pipeline key (hex) / M<TAB>task shader key<TAB>mesh pipeline key (hex). Row order is first-use order and is kept (rows are only appended).

How rows arrive (the way MacNativeGames does it for Tears of the Kingdom): the app compares what it built (pso_user.tsv beside its save folder) with the list it
shipped, and keeps the rest in shader-list-contribution.txt in ~/Library/Application Support/nxnative/<title ID>/. Each time 100 new rows have built up, it asks
when the game closes: Send opens the "Shader list" issue form on GitHub and shows the file in Finder to drag in; nothing is sent by the app itself.
Each new form is read by .github/workflows/shader-lists.yml (collect --issue <n> --apply --json), which commits the rows to main and closes the issue.

  tools/shader_list.py stats                                every game's list: rows by kind, its engine
  tools/shader_list.py new <game>                           your own app's rows the list lacks → shader-list-<title ID>.txt (to send, or to merge)
  tools/shader_list.py merge <game> <file> [...] [--drop-unknown]   add contributed rows to a game's list (checked as collect checks them)
  tools/shader_list.py collect [--issue <n>] [--apply] [--close] [--drop-unknown] [--json]  the open "shader list" issues on GitHub (gh), or one: read each
                                                            file (attached to the issue or to a comment), check it, report; --apply adds the rows to the lists,
                                                            --close then thanks and closes each issue it took; --json ends with one JSON line for the workflow
  tools/shader_list.py ship <game> <out pso_manifest.tsv[.gz]> [--base <engine's own list>]   the list a build ships (hermit.py build runs it)

--build <id> picks one of a game's builds (Mario Kart World: switch2mac, nxnative) for new, merge and ship; new takes the installed one by default (s2m_build.txt
in the game's data folder), the others the first. collect sends each contribution to the build whose engine its header names
(an older commit: the build that was pinned to it, from the repository's history), and refuses one whose build is not certain. Each file of an issue is read by
itself: a new one in a comment counts even when the first was refused. MacNativeGames' builds have no list here: MacNativeGames keeps its own.

<game> is a games/ folder name (mario-kart-world) or a title ID. A contribution's header names its game and engine; rows whose shader keys are not the game's
(checked where the game's shader table is at hand) refuse the file unless --drop-unknown. nxnative publishes no such table for most games: a list from another
of its commits is then compared with the shaders already recorded for the game (seed_keys), and taken when enough of them are the same.
"""
import gzip, time, json, re, subprocess, sys, urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ROW = re.compile(r'^(S\t[0-9a-f]{16}_[a-z0-9]+\t\d+|C\t[0-9a-f]{16}_[a-z0-9]+|R\t[0-9a-f]+|M\t(?:[0-9a-f]{16}_[a-z0-9]+|-)\t[0-9a-f]+)$')   # keys, stages, render state and mesh pipeline state as hex: nothing else is accepted
HEAD = re.compile(r'^# (?:native|switch2mac) shader list.*\bgame=([0-9A-Fa-f]{16})\b.*\bengine=([\w.-]+)')   # a list's or a contribution's first line; switch2mac reads older files
ATTACH = re.compile(r'https://github\.com/(?:user-attachments/files|[\w.-]+/[\w.-]+/files)/[^\s)\]>"]+')
LABEL = 'shader-list'


def lists():   # one entry a game and build (a game with one "engine" has one build, its list shader_list.tsv)
    out = []
    for p in sorted((ROOT / 'games').glob('*/game.json')):
        g = json.loads(p.read_text())
        bs = g.get('builds') or [{'id': g['engine']['kind'], 'engine': g['engine'], 'shader_list': 'shader_list.tsv'}]
        wip = [{'id': f'{k}-untested', 'engine': e, 'shader_list': f'shader_list-{k}.tsv'} for k, e in g.get('wip', {}).items()]   # a port still in progress (hermit.py untested_builds)
        for b in bs + wip:
            e = b['engine']
            if e['kind'] == 'macnativegames': continue   # MacNativeGames keeps its own list for its ports: none here, and never a row of theirs in another build's
            # engine_id: what a list and a contribution name. Hermit's own engine keeps "switch2mac" across its commits (its shader keys change only with its translator,
            # which Hermit controls); another engine is named with its commit. engine_dir: where hermit.py build fetched it (engines/<kind>-<commit>)
            out.append(dict(g, engine=e, build=b['id'], multi=len(bs + wip) > 1, dir=p.parent, list=p.parent / b.get('shader_list', 'shader_list.tsv'),
                            engine_dir=ROOT / f'engines/{e["kind"]}-{e["commit"][:12]}', engine_id='switch2mac' if e['kind'] == 'switch2mac' else f'{e["kind"]}-{e["commit"][:12]}'))
    return out


def games():   # title ID → the game's entries, one a build
    out = {}
    for g in lists(): out.setdefault(g['title_id'], []).append(g)
    return out


def label(g): return g['name'] + (f' ({g["build"]} build)' if g['multi'] else '')


def game(name, build=None, installed=False):   # installed: no --build means the build the player has, not the first
    for t, gs in games().items():
        if name.upper() == t or name == gs[0]['dir'].name:
            note = Path.home() / f'Library/Application Support/nxnative/{t}/s2m_build.txt'   # the build the player has (hermit.py install notes it)
            if not build: build = note.read_text().strip() if installed and note.exists() else gs[0]['build']
            for g in gs:
                if g['build'] == build: return g
            sys.exit(f'{gs[0]["name"]} has no build {build!r} ({", ".join(g["build"] for g in gs)})')
    sys.exit(f'{name}: not a game here ({", ".join(gs[0]["dir"].name for gs in games().values())})')


def rows(text):
    return [l for l in text.replace('\r', '').splitlines() if ROW.match(l)]


def header(text):   # (title ID, engine) from the first header line, or None. Any line: an issue's form text comes before its attached file's header
    for l in text.replace('\r', '').splitlines():
        m = HEAD.match(l)
        if m: return m[1].upper(), m[2]
    return None


def known_keys(g):   # the game's shader keys, or None when its table is not at hand (its rows are then checked by form only)
    m = g['engine_dir'] / f'dm/games/{g["title_id"]}/shader_map.tsv'   # Hermit's and nxnative's engines carry the game's shader map
    text = m.read_text() if m.exists() else remote_map(g)   # no engine fetched here (GitHub's runner): the map from the engine's repository at its pinned commit
    if text is None: return None
    keys = set(re.findall(r'^\S+\t\d+\t\w+\t([0-9a-f]{16})\b', text, re.M))
    rt = g['dir'] / 'runtime_shaders.tsv'
    if rt.exists(): keys |= set(re.findall(r'^([0-9a-f]{16})\t', rt.read_text(), re.M))
    return keys


_MAPS = {}
def remote_map(g):   # dm/games/<title ID>/shader_map.tsv of the build's engine repository at its pinned commit (GitHub raw), or None
    e = g['engine']; m = re.search(r'github\.com/([\w.-]+/[\w.-]+?)(?:\.git)?$', e.get('repo', ''))
    if not m: return None
    url = f'https://raw.githubusercontent.com/{m[1]}/{e["commit"]}/dm/games/{g["title_id"]}/shader_map.tsv'
    if url not in _MAPS:
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'switch2mac'}), timeout=60) as r: _MAPS[url] = r.read(64 << 20).decode('utf-8', 'replace')
        except Exception: _MAPS[url] = None
    return _MAPS[url]


_LAST = {}
def last_map(g):   # the newest shader map the build's engine committed, when its pinned commit has none (nxnative makes them at build time since fa07c09f1624), or None
    e = g['engine']; m = re.search(r'github\.com/([\w.-]+/[\w.-]+?)(?:\.git)?$', e.get('repo', ''))
    if not m: return None
    at = (m[1], g['title_id'], e['commit'])
    if at in _LAST: return _LAST[at]
    r = subprocess.run(['gh', 'api', f'repos/{m[1]}/commits?path=dm/games/{g["title_id"]}/shader_map.tsv&sha={e["commit"]}&per_page=1',
                        '-q', '.[0].parents[0].sha // empty'], capture_output=True, text=True)   # the commit that removed it: its parent still has it
    if r.returncode == 0: _LAST[at] = known_keys(dict(g, engine=dict(e, commit=r.stdout.strip()), engine_dir=ROOT / 'engines/none')) if r.stdout.strip() else None
    return _LAST.get(at)   # a failed lookup is not kept: the next file asks again


def text_of(data):   # a list's text, compressed (nxnative's pso_manifest.tsv.gz) or not
    return (gzip.decompress(data) if data[:2] == b'\x1f\x8b' else data).decode('utf-8', 'replace')


SEED_SHARE = 0.02   # of a list's shaders, how many must be recorded for the game already. Measured 2026-12-25: of 3,003 pairs of different games 2,922 share none, and the least a real list shared was 3.6 %
# (#169). Games made with one engine can share more (Resident Evil 7 and Village a fifth): there only the title in the file's header tells them apart
_SEEDS = {}
def seed_keys(g):   # the shaders already recorded for this game: nxnative's own seed list and playtest list at the build's pinned commit, and Hermit's shared list
    e = g['engine']; m = re.search(r'github\.com/([\w.-]+/[\w.-]+?)(?:\.git)?$', e.get('repo', ''))
    if not m: return set()
    at = (m[1], g['title_id'], e['commit'])
    if at not in _SEEDS:
        keys = set()
        for names in (('pso_manifest.tsv.gz', 'pso_manifest.tsv'), ('shader_seen.tsv',)):
            for n in names:
                try: t = text_of(fetch_bytes(f'https://raw.githubusercontent.com/{m[1]}/{e["commit"]}/dm/games/{g["title_id"]}/{n}'))
                except urllib.error.HTTPError as x:
                    if x.code != 404: raise   # GitHub unreachable: the run stops, so no list is refused for it
                    continue
                keys |= {k for r in rows(t) for k in row_keys(r)} if n != 'shader_seen.tsv' else set(re.findall(r'^([0-9a-f]{16})\b', t, re.M))
                break
        _SEEDS[at] = keys
    return _SEEDS[at] | {k for r in (rows(g['list'].read_text()) if g['list'].exists() else []) for k in row_keys(r)}


def pinned_by(gs, engine):   # the one build of these whose game.json ever named this engine commit (Hermit's git history), or None: several builds can share an engine kind
    commit = engine.rsplit('-', 1)[-1]
    if not re.fullmatch(r'[0-9a-f]{12}', commit): return None
    path = (gs[0]['dir'] / 'game.json').relative_to(ROOT).as_posix(); ids = set()
    git = lambda *a: subprocess.run(['git', '-C', str(ROOT), *a], capture_output=True, text=True).stdout
    for h in git('log', '--format=%H', f'-S{commit}', '--', path).split():
        try: old = json.loads(git('show', f'{h}:{path}'))
        except ValueError: continue
        ids |= {b['id'] for b in old.get('builds') or [] if b['engine']['commit'].startswith(commit) and f'{b["engine"]["kind"]}-{commit}' == engine}
    found = [g for g in gs if g['build'] in ids]
    return found[0] if len(found) == 1 else None


def build_for(gs, engine):   # the build a contribution belongs to, or None when that is not certain (lists never mix)
    kind = lambda e: e.rsplit('-', 1)[0] if e != 'switch2mac' else e
    exact = [g for g in gs if g['engine_id'] == engine]
    if exact:
        if len(exact) == 1 or len({g['list'] for g in exact}) == 1: return exact[0]
        return None
    same = [g for g in gs if kind(g['engine_id']) == kind(engine)]
    return same[0] if len(same) == 1 else pinned_by(same, engine) if same else None


def check(g, text, drop_unknown):   # (rows to add, problems): problems refuse the file
    h = header(text); bad = []
    if h and h[0] != g['title_id']: bad.append(f'it is for title {h[0]}, not {g["name"]} ({g["title_id"]})')
    got = rows(text); keys = known_keys(g); unknown = []
    if keys is None and h and h[1] != g['engine_id'] and g['engine_id'] != 'switch2mac' and h[1].rsplit('-', 1)[0] == g['engine_id'].rsplit('-', 1)[0]:
        keys = last_map(g)   # a list from another commit is only taken checked
    if keys is not None:
        unknown = [r for r in got if any(k not in keys for k in row_keys(r))]
    # Another commit of the same engine kind: nxnative keys a shader by the game's own code, so the keys hold across its commits; the file is taken when every shader it names
    # (pipeline rows included) is in this build's map. Another kind is refused: Hermit's engine and nxnative key shaders differently
    other = h and h[1] != g['engine_id']
    same_kind = other and g['engine_id'] != 'switch2mac' and h[1].rsplit('-', 1)[0] == g['engine_id'].rsplit('-', 1)[0]
    if same_kind and keys is None:   # no map anywhere: nxnative publishes none for most games. The list's title and shaders say whether it is this game's; the rows of
        # shaders nobody has recorded yet are what players' lists are for, so they are taken too (the game skips a row whose shader it does not have)
        names = {k for r in got for k in row_keys(r)}; seed = seed_keys(g); known = len(names & seed)
        if not seed: bad.append(f'it was recorded with another version of the build, and no shaders are recorded for {g["name"]} yet to compare it with. Please build the game again and play; the next list can be used')
        elif known < SEED_SHARE * len(names): bad.append(f'only {known} of its {len(names)} shaders were recorded for {g["name"]} before (another game or version?)')
    elif other and not same_kind:
        bad.append(f'it was recorded with engine {h[1]}; {label(g)}\'s list is for {g["engine_id"]}: keys differ between engines')
    # A list recorded on an older (or newer) commit of the same engine names a few shaders that commit's map has and this one's lacks: those rows are dropped, the rest taken
    # (players' engines always lag the newest pin a little). Unknown rows from the build's own commit still refuse the file: another game or version
    if keys is not None:
        if unknown and not drop_unknown and not same_kind: bad.append(f'{len(unknown)} of its {len(got)} rows name shaders {g["name"]} does not have (another game or version?): --drop-unknown drops them')
        drop = set(unknown); got = [r for r in got if r not in drop]
    return got, bad, unknown


def row_keys(r):   # the shader keys a row names: S / C its key; R / M the keys inside its pipeline state (hex of ASCII '<16 hex>_<variant>' fields)
    t, v, *rest = r.split('\t')
    if t in 'SC': return [v[:16]]
    try:
        keys = [v[:16]] if t == 'M' and v != '-' else []
        for pipeline in (v, *rest):
            keys += [k.decode() for k in re.findall(rb'([0-9a-f]{16})_', bytes.fromhex(pipeline))]
        return keys
    except ValueError: return []


def append(g, new):   # rows the list lacks, appended in their order; the count added
    have = set(rows(g['list'].read_text())); add = [r for r in dict.fromkeys(new) if r not in have]
    if add:
        t = g['list'].read_text(); g['list'].write_text(t + ('' if t.endswith('\n') else '\n') + ''.join(r + '\n' for r in add))
    return len(add)


def gh(*a):
    r = subprocess.run(['gh', *a], capture_output=True, text=True)
    if r.returncode: sys.exit(f'gh {" ".join(a[:3])}: {r.stderr.strip()}')
    return r.stdout


def repo():
    url = subprocess.run(['git', '-C', ROOT, 'remote', 'get-url', 'origin'], capture_output=True, text=True).stdout.strip()
    m = re.search(r'github\.com[:/]([\w.-]+/[\w.-]+?)(?:\.git)?$', url)
    if not m: sys.exit(f'origin is not a GitHub repository: {url}')
    return m[1]


def fetch_bytes(url, cap=32 << 20):   # 32 MB at most, and one byte more when there is more
    for attempt in range(4):   # GitHub's attachment host sometimes answers 502/503/504 for a moment (#28's comment run): try again before giving up
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'switch2mac'}), timeout=60) as r:
                return r.read(cap + 1)
        except (urllib.error.HTTPError, urllib.error.URLError, TimeoutError) as e:
            if attempt == 3 or (isinstance(e, urllib.error.HTTPError) and e.code < 500): raise
            time.sleep(5 * (attempt + 1))


def fetch(url):   # an issue attachment: text only, 32 MB at most (#20's list was 2.7 MB: a 2 MB cap cut it mid-row)
    cap = 32 << 20; data = fetch_bytes(url, cap)
    if len(data) > cap: data = data[:data.rfind(b'\n', 0, cap) + 1]   # cut at the cap: never keep a half-read last row
    return data.decode('utf-8', 'replace')


def attached(url):   # an attachment's text, or '' when it is gone (404): the issue's other files still count. Any other failure stops the run, so no file is called missing when GitHub was unreachable
    try: return fetch(url)
    except urllib.error.HTTPError as e:
        if e.code in (403, 404, 410): return ''
        raise


def parts(text):   # a text cut at its header lines: lists pasted one after the other are read one by one
    out = [[]]
    for l in text.replace('\r', '').splitlines():
        if HEAD.match(l): out.append([])
        out[-1].append(l)
    return ['\n'.join(x) for x in out if x]


def read_files(texts, gs, tid, drop):   # an issue's texts (its form, its comments, each attached file), each read as a list of its own under its own header, so a new file in a
    texts = [p for t in texts for p in parts(t)]; heads = {h for h in map(header, texts) if h}   # comment is not judged by the first one's header and rows of two builds never mix: ([(build, rows)], [why a file was refused])
    good, bad = [], []
    for t in texts:
        if not rows(t): continue
        h = header(t) or (next(iter(heads)) if len(heads) == 1 else None)   # rows pasted apart from their header
        if h and h[0] != tid: bad.append(f'The file could not be used: it is for title {h[0]}, not {gs[0]["name"]} ({tid}).'); continue
        g = build_for(gs, h[1]) if h else gs[0] if not gs[0]['multi'] else None
        if g is None:
            if h and h[1].endswith('-untested'): bad.append('It is from an untested build, which does not have a shared shader list yet.')
            elif h and h[1] == 'unknown': bad.append(f'The file does not say which of {gs[0]["name"]}\'s builds recorded it, and each build has a list of its own. Please restart Hermit, build the game again with it and play; the next list should name its build.')
            else: bad.append(f'The file does not say for certain which of {gs[0]["name"]}\'s builds recorded it (engine {h[1] if h else "not named"}), and each build has a list of its own.')
            continue
        got, why, unknown = check(g, t, drop)
        if why: bad.append('The file could not be used: ' + '; '.join(why) + '.')
        elif got: good.append((g, got, len(unknown)))
        else: bad.append('The file could not be used: every shader it names is from another version of the game or its build.')
    return good, bad


def main():
    argv = sys.argv[1:]; opt = lambda k: argv[argv.index(k) + 1] if k in argv[:-1] else None
    base, build = opt('--base'), opt('--build')
    a = [x for i, x in enumerate(argv) if not x.startswith('--') and not (i and argv[i - 1] in ('--base', '--build', '--issue'))]; flags = {x for x in argv if x.startswith('--')}
    drop = '--drop-unknown' in flags
    if not a: sys.exit(__doc__)
    if a[0] == 'stats':
        for g in lists():
            r = rows(g['list'].read_text()) if g['list'].exists() else []
            print(f'{label(g)} ({g["title_id"]}), engine {g["engine_id"]}: {len(r)} rows (S {sum(x[0] == "S" for x in r)}, C {sum(x[0] == "C" for x in r)}, R {sum(x[0] == "R" for x in r)}) in {g["list"].relative_to(ROOT)}')
    elif a[0] == 'new' and len(a) == 2:
        g = game(a[1], build, installed=True); user = Path.home() / f'Library/Application Support/nxnative/{g["title_id"]}/pso_user.tsv'
        if not user.exists(): sys.exit(f'{user} does not exist yet: play the game first')
        have = set(rows(g['list'].read_text())); new = [r for r in dict.fromkeys(rows(user.read_text())) if r not in have]
        out = Path(f'shader-list-{g["title_id"]}.txt')
        out.write_text(f'# native shader list contribution\tgame={g["title_id"]}\tengine={g["engine_id"]}\n' + ''.join(r + '\n' for r in new))
        print(f'{len(new)} new rows → {out.resolve()}' + ('' if new else ' (nothing to send)'))
    elif a[0] == 'merge' and len(a) >= 3:
        g = game(a[1], build); n = 0
        for f in a[2:]:
            got, bad, unknown = check(g, Path(f).read_text(errors='replace'), drop)
            if bad: print(f'{f}: refused: ' + '; '.join(bad)); continue
            k = append(g, got); n += k
            print(f'{f}: {len(got)} rows, {k} new' + (f', {len(unknown)} of other shaders dropped' if unknown else ''))
        print(f'{g["list"].relative_to(ROOT)}: {n} rows added')
    elif a[0] == 'collect':
        gs = games(); byname = {g[0]['name'].lower(): g[0] for g in gs.values()}
        one = opt('--issue'); res = []
        if one: issues = [json.loads(gh('issue', 'view', one, '--repo', repo(), '--json', 'number,title,body,url,comments'))]
        else: issues = json.loads(gh('issue', 'list', '--repo', repo(), '--label', LABEL, '--state', 'open', '--limit', '200', '--json', 'number,title,body,url,comments'))
        if not issues: print('no open shader list issues'); return
        everything = {g['title_id']: g['name'] for g in map(json.loads, (p.read_text() for p in (ROOT / 'games').glob('*/game.json')))}   # also the games whose only build keeps its list elsewhere
        def out(i, ok, **kw):   # --json: one line a issue, for the workflow (.github/workflows/shader-lists.yml)
            res.append(dict(number=i['number'], ok=ok, **kw))
        for i in issues:
            posts = [i['body'] or ''] + [c.get('body') or '' for c in i.get('comments', []) if c.get('author', {}).get('login') != 'github-actions']   # a file dragged into a comment counts too
            texts = posts + [attached(u) for u in dict.fromkeys(u for t in posts for u in ATTACH.findall(t))]
            blob = '\n'.join(texts); heads = [h[0] for h in map(header, texts) if h]
            tid = next((x for x in reversed(heads) if x in gs), heads[-1] if heads else None) or next((t for t in everything if t in blob.upper()), None) or next((g['title_id'] for n, g in byname.items() if n in (i['title'] or '').lower()), None)
            if tid not in gs:
                h = next((h for h in map(header, reversed(texts)) if h), None)
                why = ('It is from an untested build, which does not have a shared shader list yet.' if h and h[1].endswith('-untested')
                       else f'{everything[tid]} is built with MacNativeGames, which keeps its own shader list, so Hermit has none for it.' if tid in everything else 'It names no game Hermit has.')
                print(f'#{i["number"]}: {why} (left open)'); out(i, False, problem=why); continue
            name = gs[tid][0]['name']; good, bad = read_files(texts, gs[tid], tid, drop)
            if not good:
                why = bad[-1] if bad else ('No shader rows came through: the file is missing or empty. Please drag the newest `shader-list-<title ID>-<date>.txt` into a comment here. '   # the newest file's
                                           f'To find it: in Finder, choose Go > Go to Folder and enter `~/Library/Application Support/nxnative/{tid}`.')
                print(f'#{i["number"]} {name}: {why} (left open)'); out(i, False, game=name, problem=why); continue
            k = n = other = 0; labels = []; new = {}
            for g, got, unknown in good:
                if g['list'] not in new: new[g['list']] = set(rows(g['list'].read_text()))
                add = [r for r in dict.fromkeys(got) if r not in new[g['list']]]; new[g['list']] |= set(add)
                if '--apply' in flags: append(g, add)
                k += len(add); n += len(got); other += unknown
                if label(g) not in labels: labels.append(label(g))
            print(f'#{i["number"]} {" and ".join(labels)}: {n} rows, {k} new' + (f', {other} of other shaders dropped' if other else '') + (f', {len(bad)} other file(s) not used' if bad else '') + ('' if '--apply' in flags else ' (dry run: --apply adds them)'))
            g = good[-1][0]; out(i, True, game=name, build=g['build'], label=' and '.join(labels), rows=n, new=k)
            if '--apply' in flags and '--close' in flags:
                gh('issue', 'close', str(i['number']), '--repo', repo(), '--comment', f'Thank you! {k} new rows were added to {g["name"]}\'s shared shader list; the next build carries them.' if k else f'Thank you! {g["name"]}\'s shared shader list already had all of these rows.')
        if '--apply' in flags and not one: print('lists updated: check `git diff games/*/shader_list.tsv`, then commit')
        if '--json' in flags: print('JSON ' + json.dumps(res))
    elif a[0] == 'ship' and len(a) == 3:
        g = game(a[1], build)
        bt = text_of(Path(base).read_bytes()) if base and Path(base).exists() else ''
        have = [l for l in bt.splitlines() if l and not l.startswith('#')]   # every row of the engine's own list, also the kinds Hermit's lists do not hold (M and G: mesh and geometry pipelines)
        seen = set(have); mine = [r for r in rows(g['list'].read_text()) if r not in seen]
        out = (f'# Prewarm seed list (shipped in the app, next to shader_map.tsv): Hermit\'s shared shader list for {g["name"]} ({g["engine_id"]})'
                              + (', after the engine\'s own' if have else '') + '\n' + ''.join(r + '\n' for r in have + mine)).encode()
        Path(a[2]).write_bytes(gzip.compress(out, 6, mtime=0) if a[2].endswith('.gz') else out)
        print(f'{label(g)}: {len(have) + len(mine)} rows shipped ({len(mine)} from games/{g["dir"].name}/{g["list"].name})')
    else: sys.exit(__doc__)


if __name__ == '__main__':
    main()
