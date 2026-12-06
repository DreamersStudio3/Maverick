"""Object graphs: the graph lives in runtime UObjects (tagged properties), not in EdGraph pins.
  PCG          PCGGraph.Nodes -> PCGNode{SettingsInterface, InputPins, OutputPins} -> PCGPin{Properties.Label, Edges} -> PCGEdge{InputPin, OutputPin}
  Movie Graph  MovieGraphConfig.AllNodes (+ InputNode, OutputNode) -> MovieGraphNode{InputPins, OutputPins} -> MovieGraphPin -> MovieGraphEdge
  MetaSound    RootMetasoundDocument.RootGraph.PagedGraphs[0]{Nodes, Edges}; node class from Dependencies (needs Guid decoding)
Each adapter builds {id: dict(name, head, ins=[(label, [(src_id, src_label)])], outs=[label])}; emit() prints every sink
(outputs feed nothing) as a nested expression, binding a node used more than once as (let $name ...).
Node flags: thru (wire-only, bypassed), let (always bound, e.g. named reroutes), atom (literal printed inline), lits {label: value}.
  python bpread.py <asset>            summary (node count, sinks, subgraphs)
  python bpread.py <asset> '*'        whole graph      python bpread.py <asset> <NodeName>   one node's expression"""
import sys
from collections import Counter

NOISE = ('Seed', 'CachedOverridableParams', 'PropertyGuid', 'bExposeToLibrary', 'Category', 'Description', 'DebugSettings',
         'bEnabled', 'bDebug', 'DeterminismSettings', 'ExecutionMode', 'bUseSeed', 'PositionX', 'PositionY', 'NodeTitle',
         'NodeComment', 'NodeCommentColor', 'bIsDisabled')

def emit(nodes, sinks):
    uses = Counter()
    for n in nodes.values():
        for _, srcs in n['ins']:
            for s in {x[0] for x in srcs}: uses[s] += 1
    shared = {k for k, c in uses.items() if c > 1 and not nodes.get(k, {}).get('atom')} | {k for k, n in nodes.items() if n.get('let')}
    done, lets, busy = set(), [], set()
    def ex(src, label):
        n = nodes.get(src)
        if n is None: return '?'
        if n.get('atom'): return n['head']   # literals (material constants) inline, never bound
        if src in shared or src in busy:
            nm = '$' + n['name']
            if src not in done and src not in busy:
                done.add(src); lets.append(f"(let {nm} {call(src)})")
            r = nm
        else: r = call(src)
        return f"(.{label} {r})" if len(n['outs']) > 1 and label else r
    def call(k):
        busy.add(k); n = nodes[k]; parts = []
        for lab, srcs in n['ins']:
            if not srcs:
                if lab in n.get('lits', {}): parts.append(f"{lab}={n['lits'][lab]}")
                continue
            vs = [ex(s, l) for s, l in srcs]
            parts.append((f"{lab}=" if lab else '') + (vs[0] if len(vs) == 1 else '[' + ' '.join(vs) + ']'))
        busy.discard(k)
        return f"({n['head']}{(' ' + ' '.join(parts)) if parts else ''})"
    body = [call(k) for k in sinks]
    return lets + body

def bypass(nodes):
    """Wire pass-through nodes (reroutes, named-reroute usages, input templates) straight to their source and drop them."""
    def res(s_, l_, depth=0):
        n = nodes.get(s_)
        if n and n.get('thru') and depth < 50:
            src = next((x for _, ss in n['ins'] for x in ss), None)
            if src: return res(*src, depth + 1)
        return s_, l_
    for n in nodes.values(): n['ins'] = [(lab, [res(*x) for x in ss]) for lab, ss in n['ins']]
    return {k: n for k, n in nodes.items() if not n.get('thru')}

def emit_resolved(nodes, sinks):
    nodes = bypass(nodes); return emit(nodes, [k for k in sinks if k in nodes])

def _pins_edges(G, node_ids):
    """Generic PCG/MovieGraph pin+edge decode. Returns ins/outs per node."""
    X, T, deep = G['exports'], G['tags_of'], G['deep']
    owner, label, outset = {}, {}, set()
    for k in node_ids:
        t = T(X[k - 1])
        for side in ('InputPins', 'OutputPins'):
            for r in t.get(side) or []:
                i = getattr(r, 'i', 0)
                if i <= 0: continue
                owner[i] = k; lb = deep(T(X[i - 1]), 'Label'); label[i] = str(lb).replace(' ', '_') if lb not in (None, '', 'None') else ''
                if side == 'OutputPins': outset.add(i)
    ins, outs = {k: [] for k in node_ids}, {k: [] for k in node_ids}
    for k in node_ids:
        t = T(X[k - 1])
        outs[k] = [label[getattr(r, 'i', 0)] for r in t.get('OutputPins') or [] if getattr(r, 'i', 0) in label]
        for r in t.get('InputPins') or []:
            ip = getattr(r, 'i', 0)
            if ip not in label: continue
            srcs = []
            for er in T(X[ip - 1]).get('Edges') or []:
                ei = getattr(er, 'i', 0)
                if ei <= 0: continue
                et = T(X[ei - 1]); a, b_ = getattr(et.get('InputPin'), 'i', 0), getattr(et.get('OutputPin'), 'i', 0)
                other = a if b_ == ip else b_
                if other in owner and other in outset: srcs.append((owner[other], label[other]))
            ins[k].append((label[ip], srcs))
    return ins, outs

def _settings_head(G, r, strip_cls, special):
    X, T = G['exports'], G['tags_of']
    i = getattr(r, 'i', 0)
    if i <= 0: return str(r or '?')
    e = X[i - 1]; c = str(e['clsname'] or '?')
    h = special(G, e, c)
    if h: return h
    for p in strip_cls: c = c.removeprefix(p)
    c = c.removesuffix('_C').removesuffix('Settings').removesuffix('Node')
    d = G['obj_desc'](r, skip=NOISE + tuple(k for k in T(e) if k.startswith('bOverride_')), n=8)
    return c + (d[d.index(' {'):] if ' {' in d else '')

def _pcg_special(G, e, c):
    T, deep, X = G['tags_of'], G['deep'], G['exports']
    if c == 'PCGGraphInputOutputSettings': return None
    if c in ('PCGSubgraphSettings', 'PCGLoopSettings'):
        inst = deep(T(e), 'SubgraphInstance'); g = None
        if getattr(inst, 'i', 0) > 0: g = deep(T(X[inst.i - 1]), 'Graph')
        g = g or deep(T(e), 'Subgraph')
        return ('loop ' if c == 'PCGLoopSettings' else 'subgraph ') + (G['short'](g) if g else 'dynamic')   # no graph: set at run time via SubgraphOverride
    if c == 'PCGUserParameterGetSettings': return 'param ' + str(deep(T(e), 'PropertyName') or '?')
    return None

def _pcg(G):
    X, T, deep = G['exports'], G['tags_of'], G['deep']
    def is_pcg(e):   # PCGGraph or a subclass (ProceduralVegetationGraph): its Nodes point at PCGNode exports
        if 'Graph' not in str(e['clsname'] or ''): return False
        ns = T(e).get('Nodes') if str(e['clsname']).endswith('Graph') else None
        return bool(ns) and any(str(X[r.i - 1]['clsname']) == 'PCGNode' for r in ns[:3] if getattr(r, 'i', 0) > 0)
    gi = next((i for i, e in enumerate(X, 1) if str(e['clsname']) == 'PCGGraph' and e['outer'] == 0), None) or \
         next((i for i, e in enumerate(X, 1) if is_pcg(e)), None)
    if not gi: return None
    t = T(X[gi - 1])
    io = {getattr(t.get('InputNode'), 'i', 0): 'input', getattr(t.get('OutputNode'), 'i', 0): 'output'}
    ids = [r.i for r in t.get('Nodes') or [] if getattr(r, 'i', 0) > 0] + [k for k in io if k > 0]
    for j, e in enumerate(X, 1):   # embedded graphs (inline subgraphs, PCGGraph_0 under the asset): same nodes dict, own sinks
        if j != gi and str(e['clsname']) == 'PCGGraph':
            et = T(e); ids += [r.i for r in (et.get('Nodes') or []) + [et.get('InputNode'), et.get('OutputNode')] if getattr(r, 'i', 0) > 0 and r.i not in ids]
    ins, outs = _pins_edges(G, ids)
    nodes = {}
    for k in ids:
        nt = T(X[k - 1]); title = nt.get('NodeTitle')
        head = io.get(k) or _settings_head(G, nt.get('SettingsInterface') or nt.get('DefaultSettings'), ('PCG',), _pcg_special)
        if title and str(title) not in ('None', '') and str(title).replace(' ', '').lower() not in head.replace(' ', '').lower(): head += f' "{title}"'
        nodes[k] = dict(name=X[k - 1]['name'], head=head, ins=ins[k], outs=outs[k])
        sc = str(X[getattr(nt.get('SettingsInterface'), 'i', 1) - 1]['clsname'] or '')
        if sc in ('PCGRerouteSettings', 'PCGNamedRerouteUsageSettings'): nodes[k]['thru'] = True
        if sc == 'PCGNamedRerouteDeclarationSettings':   # a named wire: bind once under its title
            nodes[k].update(let=True, name=str(title or X[k - 1]['name']).replace(' ', '_'), head='reroute', outs=['Out'])
    comments = [deep(c, 'NodeComment') for c in t.get('CommentNodes') or [] if isinstance(c, dict)]
    return 'pcg', X[gi - 1]['name'], nodes, [' '.join(str(c).split()) for c in comments if c]

def _movie(G):
    X, T = G['exports'], G['tags_of']
    gi = next((i for i, e in enumerate(X, 1) if str(e['clsname']) == 'MovieGraphConfig' and e['outer'] == 0), None)
    if not gi: return None
    gt = T(X[gi - 1])   # AllNodes lacks the Input/Output nodes, which are separate properties (as in PCG)
    ids = [r.i for r in (gt.get('AllNodes') or []) + [gt.get('InputNode'), gt.get('OutputNode')] if getattr(r, 'i', 0) > 0] or \
          [i for i, e in enumerate(X, 1) if str(e['clsname'] or '').startswith('MovieGraph') and 'Node' in str(e['clsname'])]   # e.g. ...OutputNode_JPG
    ins, outs = _pins_edges(G, ids)
    special = lambda G_, e, c: 'input' if c == 'MovieGraphInputNode' else 'output' if c == 'MovieGraphOutputNode' else None
    nodes = {k: dict(name=X[k - 1]['name'], head=_settings_head(G, _ref(X, k), ('MovieGraph',), special), ins=ins[k], outs=outs[k]) for k in ids}
    return 'movie-graph', X[gi - 1]['name'], nodes, []

def _ref(X, k):
    class R(str): pass
    r = R(X[k - 1]['name']); r.i = k; return r

LIT = {'Boolean': 'AsBoolean', 'Integer': 'AsInteger', 'Float': 'AsFloat', 'String': 'AsString', 'UObject': 'AsUObject'}
G_short = str
def _lit(v):
    """FMetasoundFrontendLiteral -> text (Type picks the As* array; *Array types keep the list)."""
    if not isinstance(v, dict): return None
    ty = str(v.get('Type') or '').split('::')[-1]
    if ty in ('None', ''): return None
    base = ty.removesuffix('Array'); xs = v.get(LIT.get(base, ''), [])
    if not isinstance(xs, list): return str(xs)
    xs = ['"' + str(x) + '"' if base == 'String' else G_short(x) for x in xs]
    return ('[' + ' '.join(xs) + ']') if ty.endswith('Array') else (xs[0] if xs else None)

def _metasound(G):
    global G_short
    X, T = G['exports'], G['tags_of']
    e = next((e for e in X if str(e['clsname'] or '').startswith('MetaSound') and e['outer'] == 0), None)
    if not e: return None
    G['GUIDS'] = True; e.pop('tags', None)                # node/vertex IDs are Guids
    G_short = G['short']
    doc = T(e).get('RootMetasoundDocument') or T(e).get('RootMetaSoundDocument')
    if not isinstance(doc, dict): return None
    rg = doc.get('RootGraph') or {}
    pages = rg.get('PagedGraphs') or ([rg.get('Graph')] if rg.get('Graph') else [])
    if not pages: return None
    gr = pages[0]
    cls = {}
    for dep in doc.get('Dependencies') or []:
        md = dep.get('Metadata') or {}; cn = md.get('ClassName') or {}
        nm = '.'.join(str(x) for x in (cn.get('Namespace'), cn.get('Name'), cn.get('Variant')) if x not in (None, '', 'None'))
        cls[dep.get('ID')] = (nm, str(md.get('Type') or '').split('::')[-1])
    src = {}                                              # (to node, to vertex) -> [(from node, from vertex)]
    for ed in gr.get('Edges') or []:
        src.setdefault((ed.get('ToNodeID'), ed.get('ToVertexID')), []).append((ed.get('FromNodeID'), ed.get('FromVertexID')))
    vname, nodes = {}, {}
    for n in gr.get('Nodes') or []:
        for v in (n.get('Interface') or {}).get('Outputs') or []: vname[(n.get('ID'), v.get('VertexID'))] = str(v.get('Name'))
    for n in gr.get('Nodes') or []:
        nid = n.get('ID'); cn, ty = cls.get(n.get('ClassID'), ('?', ''))
        itf = n.get('Interface') or {}
        head = {'Input': 'input ', 'Output': 'output ', 'Variable': 'var ', 'Literal': 'literal '}.get(ty, '')
        head = (head + str(n.get('Name'))) if head else cn
        lits = {}
        for il in n.get('InputLiterals') or []:
            lv = _lit(il.get('Value'))
            if lv is not None:
                vn = next((str(v.get('Name')) for v in itf.get('Inputs') or [] if v.get('VertexID') == il.get('VertexID')), None)
                if vn: lits[vn.replace(' ', '_')] = lv
        ins = []
        for v in itf.get('Inputs') or []:
            ss = [(f, vname.get((f, fv), '?').replace(' ', '_')) for f, fv in src.get((nid, v.get('VertexID')), [])]
            ins.append((str(v.get('Name')).replace(' ', '_'), ss))
        outs = [str(v.get('Name')).replace(' ', '_') for v in itf.get('Outputs') or []]
        if ty in ('Input', 'Output'): outs = outs[:1]
        nodes[nid] = dict(name=str(n.get('Name')).replace(' ', '_').replace('.', '_'), head=head, ins=ins, outs=outs, lits=lits)
        if ty == 'Output': nodes[nid]['ins'] = [('', ss) for _, ss in ins]
        if cn.startswith(('UE.Input.Template', 'UE.Reroute', 'UE.Output.Template')): nodes[nid]['thru'] = True   # editor-only wire nodes
    gin = []
    for v in (rg.get('Interface') or {}).get('Inputs') or []:
        dv = next((_lit(d.get('Literal')) for d in v.get('Defaults') or [] if isinstance(d, dict)), None) or _lit(v.get('DefaultLiteral'))
        gin.append(f"{v.get('Name')}:{v.get('TypeName')}" + (f"={dv}" if dv is not None else ''))
    return 'metasound', e['name'], nodes, (['inputs: ' + ', '.join(gin)] if gin else [])

ADAPTERS = (_pcg, _movie, _metasound)

def asset(G, argv):
    for ad in ADAPTERS:
        r = ad(G)
        if r: break
    else: return None
    kind, name, nodes, comments = r
    raw_edges = sum(len(ss) for n in nodes.values() for _, ss in n['ins']); raw_nodes = len(nodes)   # before reroutes are bypassed
    nodes = bypass(nodes)
    linked_out = {s for n in nodes.values() for _, ss in n['ins'] for s, _ in ss}
    sinks = [k for k in nodes if k not in linked_out and not (nodes[k]['head'] in ('input', 'output') and not any(ss for _, ss in nodes[k]['ins']))]
    sinks.sort(key=lambda k: nodes[k]['head'] == 'output')   # output last
    if len(argv) == 2:
        subs = sorted({n['head'] for n in nodes.values() if n['head'].startswith(('subgraph ', 'loop '))})
        print(f"{kind} {name}: {raw_nodes} nodes, {raw_edges} edges" + (f" ({raw_nodes - len(nodes)} reroutes folded)" if raw_nodes > len(nodes) else ''))
        print('sinks: ' + ', '.join(nodes[k]['name'] for k in sinks))
        if subs: print('subgraphs: ' + ', '.join(subs))
        for c in comments[:10]: print(f'; comment: {c[:150]}')
        return True
    sel = argv[2]
    if sel != '*':
        ks = [k for k, n in nodes.items() if n['name'] == sel]
        if not ks: print(f'no node {sel}'); return True
        sinks = ks
    print(f'; {kind} {name}')
    if sel == '*':
        for c in comments: print(f'; comment: {c[:200]}')
    print('\n'.join(emit(nodes, sinks)))
    return True
