"""Niagara scripts (system/emitter/module graphs). The parameter map (pins typed NiagaraParameterMap) orders statements
like exec does in BP; each script usage is read backward from its NiagaraNodeOutput to the input, then printed in order."""
import re
SETVARS = re.compile(r'SetVariables_[0-9A-F]{32}\.')
def _usage(v):
    return str(v or 'Function').split('::')[-1].removesuffix('Script') or '?'   # unsaved = default ENiagaraScriptUsage::Function

def node_head(G, nd):
    c = nd['cls']
    if not c.startswith('NiagaraNode'): return None
    t = G['tags_of'](nd['e']); d = lambda k: G['deep'](t, k)
    for p in nd['pins']: p['name'] = SETVARS.sub('', p['name'])
    if not nd['exec_out'] and c not in ('NiagaraNodeOutput',):   # reads the map but does not pass it on: an expression
        nd['pure'] = True; nd['exec_in'] = []
    if c == 'NiagaraNodeParameterMapGet':     # reads parameters off the map: each output pin is the parameter itself
        nd['pure'] = True; nd['exec_in'] = []; nd['value_pins'] = True; return 'get'
    if c == 'NiagaraNodeParameterMapSet': return 'set'
    if c == 'NiagaraNodeOutput': return 'output ' + _usage(d('ScriptType'))
    if c == 'NiagaraNodeInput':
        if not nd['exec_out']: nd['value_pins'] = True
        return 'input'
    if c == 'NiagaraNodeAssignment':
        nd['set_script'] = str(d('FunctionScript') or ''); return 'set-vars'
    if c == 'NiagaraNodeFunctionCall': return 'call ' + str(d('FunctionDisplayName') or d('FunctionScript') or '?')
    if c == 'NiagaraNodeOp': return str(d('OpName') or 'op').replace('::', '.')
    if c == 'NiagaraNodeEmitter': return f"emitter {d('EmitterName') or d('DisplayName') or '?'} {_usage(d('ScriptType'))}"
    if c == 'NiagaraNodeCustomHlsl':
        code = ' '.join(str(d('CustomHlsl') or '').split())
        return 'hlsl "' + (code[:80] + ('...' if len(code) > 80 else '')) + '"'
    if c == 'NiagaraNodeStaticSwitch': return 'static-switch ' + str(d('InputParameterName') or '')
    return c.removeprefix('NiagaraNode').lower()

def graph_text(G, gi, ns):
    outs = [n for n in ns if n['cls'] == 'NiagaraNodeOutput']
    if not outs: return None
    nodes, peer, args, is_flow = G['nodes'], G['peer'], G['args'], G['is_flow']
    lines = []
    for o in outs:
        chain, cur, seen = [], o, set()
        while cur and cur['k'] not in seen:       # walk the map back to the input
            seen.add(cur['k']); chain.append(cur)
            src = [q for p in cur['pins'] if p['dir'] == 0 and is_flow(p) for q in peer(p)]
            cur = nodes[src[0]['node']] if src else None
        chain.reverse()
        lines.append(f"(script {o['head'].removeprefix('output ')}")
        for n in chain:
            if n.get('set_script'):   # inline the targets of the SetVariables module this node owns
                tg = [p['name'] for gj, ms in G['graphs'].items() if G['gname'](gj).startswith(n['set_script'] + '.')
                      for m in ms if m['cls'] == 'NiagaraNodeParameterMapSet' for p in m['pins'] if p['dir'] == 0 and not is_flow(p) and p['sub'] != 'DynamicAddPin']
                if tg: n['head'] = 'set-vars ' + ' '.join(tg)
            if n['cls'] == 'NiagaraNodeOutput':     # dynamic inputs / functions return values instead of a map
                a = args(n)
                if a: lines.append(f"  (return {a})")
                continue
            if n['cls'] == 'NiagaraNodeInput' and not args(n): continue
            a = args(n); lines.append(f"  ({n['head']}{(' ' + a) if a else ''})" + (f"  ; {n['note']}" if n.get('note') else ''))
        lines[-1] += ')'
    return lines

def toc_entries(G, gi, ns):
    o = [n['head'].removeprefix('output ') for n in ns if n['cls'] == 'NiagaraNodeOutput']
    return [f"script {u}" for u in o] if o else None
