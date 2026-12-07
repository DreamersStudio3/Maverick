"""StateTree (and subclasses like AvaTransitionTree): UStateTreeState objects form the tree (Children); each state has
EnterConditions, Tasks / SingleTask, Transitions. Nodes are FStateTreeEditorNode{Node: FInstancedStruct, Instance, InstanceObject}
(FInstancedStruct decoded in bpread val()). Printed as nested (state ...) forms from the editor data's SubTrees."""
SKIPK = {'_struct', 'DeprecatedVersion', 'ID', 'bShouldStateChangeOnReselect', 'bShouldCallTick', 'bShouldCallTickOnlyOnEvents',
         'bShouldCopyBoundPropertiesOnTick', 'bShouldCopyBoundPropertiesOnExitState', 'bConsideredForCompletion', 'bTaskEnabled'}

def _node(G, en):
    """'Delay {Duration=0.5 RandomDeviation=0.2}' from an FStateTreeEditorNode dict."""
    if not isinstance(en, dict): return '?'
    nd, ins = en.get('Node') or {}, en.get('Instance') or {}
    name = str(nd.get('_struct') or 'empty')   # slot with no node type set
    for p in ('StateTree', 'Ava'): name = name.removeprefix(p)
    for s in ('Task', 'Condition', 'Evaluator'): name = name.removesuffix(s)
    bp = nd.get('TaskClass') or nd.get('ConditionClass') or nd.get('EvaluatorClass')
    if bp: name = G['short'](bp).removesuffix('_C')
    kv = []
    for d in (nd, ins):
        for k, v in d.items():
            if k in SKIPK or k.endswith('Class') or v in (None, '', [], {}, 'None') or isinstance(v, (list, dict)): continue
            kv.append(f'{k}={G["short"](v)}')
    io = getattr(en.get('InstanceObject'), 'i', 0)
    if io > 0: kv += [f'{k}={G["short"](v)}' for k, v in G['tags_of'](G['exports'][io - 1]).items()
                      if not isinstance(v, (list, dict)) and v not in (None, '', 'None') and k not in SKIPK][:4]
    op = str(en.get('ExpressionOperand') or '').split('::')[-1]
    return name + (' {' + ' '.join(kv[:8]) + '}' if kv else ''), op

def _state(G, i, ind, out, seen):
    X, T = G['exports'], G['tags_of']
    if i in seen: return
    seen.add(i); t = T(X[i - 1]); pad = ' ' * ind
    typ = str(t.get('Type') or '').split('::')[-1]
    sel = str(t.get('SelectionBehavior') or '').split('::')[-1]
    head = f"(state \"{t.get('Name')}\"" + (f' {typ.lower()}' if typ and typ != 'State' else '') + (f' select={sel}' if sel else '')
    if t.get('bEnabled') is False: head += ' disabled'
    if typ in ('Linked', 'LinkedAsset'):
        lk = G['deep'](t.get('LinkedSubtree') or {}, 'Name') or G['short'](t.get('LinkedAsset') or '?'); head += f' -> {lk}'
    out.append(pad + head + (f"  ; {' '.join(str(t['Description']).split())[:120]}" if t.get('Description') else ''))
    conds = t.get('EnterConditions') or []
    if conds:
        parts = [_node(G, c) for c in conds]
        out.append(pad + '  (enter-when ' + ' '.join((('' if j == 0 else op.lower() + ' ') + nm) for j, (nm, op) in enumerate(parts)) + ')')
    for tk in (t.get('Tasks') or []) + ([t['SingleTask']] if isinstance(t.get('SingleTask'), dict) and t['SingleTask'].get('Node') else []):
        out.append(pad + f'  (task {_node(G, tk)[0]})')
    for tr in t.get('Transitions') or []:
        if not isinstance(tr, dict): continue
        trig = str(tr.get('Trigger') or '').split('::')[-1].removeprefix('On')
        st = tr.get('State') or {}
        lt = str(st.get('LinkType') or '').split('::')[-1]
        tgt = f'"{st.get("Name")}"' if lt == 'GotoState' else lt.lower() or '?'
        ev = G['deep'](tr.get('RequiredEvent') or {}, 'TagName')
        cs = [_node(G, c)[0] for c in tr.get('Conditions') or []]
        line = f'  (on {trig}' + (f' event={ev}' if ev not in (None, 'None') else '') + f' -> {tgt}' + (f' when {" and ".join(cs)}' if cs else '')
        if tr.get('bDelayTransition'): line += f" delay={tr.get('DelayDuration')}"
        if tr.get('bTransitionEnabled') is False: line += ' disabled'
        out.append(pad + line + ')')
    for c in t.get('Children') or []:
        ci = getattr(c, 'i', 0)
        if ci > 0 and ci != i: _state(G, ci, ind + 2, out, seen)
    out[-1] += ')'

def asset(G, argv):
    X, T = G['exports'], G['tags_of']
    ed = next((i for i, e in enumerate(X, 1) if str(e['clsname'] or '').endswith('EditorData') and 'SubTrees' in T(e)), None)
    states = [i for i, e in enumerate(X, 1) if str(e['clsname']) == 'StateTreeState']
    if not states: return None
    G['GUIDS'] = True
    for i in states: X[i - 1].pop('tags', None)
    roots = [r.i for r in (T(X[ed - 1]).get('SubTrees') or []) if getattr(r, 'i', 0) > 0] if ed else []
    if not roots:   # no editor data index: states whose Parent is not a state
        roots = [i for i in states if getattr(T(X[i - 1]).get('Parent'), 'i', 0) not in states]
    main = next((e for e in X if e['outer'] == 0 and not str(e['clsname']).endswith(('MetaData',))), X[0])
    if len(argv) == 2:
        names = [str(T(X[i - 1]).get('Name')) for i in states]
        print(f"state-tree {main['name']} ({main['clsname']}): {len(states)} states")
        sch = T(X[ed - 1]).get('Schema') if ed else None
        if sch: print(f'schema: {G["short"](X[sch.i - 1]["clsname"] if getattr(sch, "i", 0) > 0 else sch)}')
        print('states: ' + ', '.join(names))
        return True
    out, seen = [f"; state-tree {main['name']}"], set()
    for r in roots: _state(G, r, 0, out, seen)
    print('\n'.join(out))
    return True
