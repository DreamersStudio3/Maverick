"""Environment Query (EQS): Root -> Option (generator) nodes; tests hang off each option as SubNodes (no pins).
Meaning lives in NodeInstance (the runtime UEnvQueryOption / UEnvQueryTest object)."""
SKIP = ('Generator', 'Tests', 'TestOrder', 'OptionName', 'VerNum')

def _inst(G, n, strip):
    t = G['tags_of'](n['e']); r = G['deep'](t, 'NodeInstance')
    return t, G['obj_desc'](r, strip=strip, skip=SKIP, n=8) if r else str(G['deep'](t, 'ClassName') or '?')

def graph_text(G, gi, ns):
    if not any(n['cls'].startswith('EnvironmentQueryGraphNode') for n in ns): return None
    T, X = G['tags_of'], G['exports']
    byname = {n['name']: n for n in G['nodes'].values()}
    root = next((n for n in ns if n['cls'] == 'EnvironmentQueryGraphNode_Root'), None)
    opts = [G['nodes'][q['node']] for p in (root['pins'] if root else []) for q in G['peer'](p)] or \
           [n for n in ns if n['cls'] == 'EnvironmentQueryGraphNode_Option']
    lines = ['(query']
    for o in opts:
        t, desc = _inst(G, o, ('EnvQuery',))
        gen = G['deep'](t, 'ClassName')                      # generator class (ClassData.ClassName)
        # the option object references its generator object; describe that one when present
        oi = getattr(G['deep'](t, 'NodeInstance'), 'i', 0)
        g = G['deep'](T(X[oi - 1]), 'Generator') if oi > 0 else None
        lines.append(f"  (option {G['obj_desc'](g, strip=('EnvQueryGenerator_',), skip=SKIP, n=8) if g else (gen or desc)}")
        for s in G['deep'](t, 'SubNodes') or []:
            sn = byname.get(str(s))
            if not sn: continue
            st, sd = _inst(G, sn, ('EnvQueryTest_',))
            w = G['deep'](st, 'TestWeightPct')
            lines.append(f"    (test {sd}" + (f" weight={w}" if w is not None and str(w) != '1.0' else '') + ')')
        lines[-1] += ')'
    lines[-1] += ')'
    return lines
