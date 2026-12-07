"""Materials, material functions/layers: the graph is UMaterialExpression* objects whose inputs are native FExpressionInput
(decoded in bpread val(): {_expr, OutputIndex, InputName, Mask}). Read backward from the material's own inputs
(BaseColor, Normal ... on Material or MaterialEditorOnlyData) or from FunctionOutput nodes. Instances print parent + overrides."""
MASKS = 'rgba'
SKIP = {'MaterialExpressionEditorX', 'MaterialExpressionEditorY', 'MaterialExpressionGuid', 'Function', 'Material', 'Outputs',
        'Desc', 'bCollapsed', 'bRealtimePreview', 'bShowOutputNameOnPin', 'bHidePreviewWindow', 'bShowMaskColorsOnPin',
        'bNeedToUpdatePreview', 'ExpressionGUID', 'Id', 'bLastPreviewed', 'SortPriority', 'PreviewValue', 'Group',
        'FunctionInputs', 'FunctionOutputs', 'MaterialFunction', 'bUsePreviewValueAsDefault', 'ParameterName', 'InputName',
        'OutputName', 'Text', 'Code', 'Inputs', 'AdditionalOutputs', 'CachedExpressionData', 'StateId', 'bCommentBubbleVisible'}

def _inputs(v, label, out):
    """Collect (label, input dict) from a property value: direct input, struct with 'Input', or arrays of those."""
    if isinstance(v, dict):
        if '_expr' not in v and getattr(v.get('Expression'), 'i', 0):   # before MaterialInputNativeSerialize: tagged struct
            v = dict(_expr=v['Expression'], OutputIndex=v.get('OutputIndex') or 0, InputName=v.get('InputName'),
                     Mask=[int(bool(v.get(k))) for k in ('Mask', 'MaskR', 'MaskG', 'MaskB', 'MaskA')])
        if '_expr' in v:
            if v.get('_expr'): out.append((label, v))
        elif isinstance(v.get('Input'), dict):
            nm = v.get('InputName') or v['Input'].get('InputName'); _inputs(v['Input'], str(nm).replace(' ', '_') if nm not in (None, 'None', '') else label, out)
    elif isinstance(v, list):
        for j, x in enumerate(v): _inputs(x, f'{label}{j}', out)

def _out_label(G, inp, outnames):
    i, m = inp.get('OutputIndex') or 0, inp.get('Mask') or [0]
    lab = (outnames[i] if i < len(outnames) else f'out{i}') if (i or len(outnames) > 1) else ''
    if m and m[0]: lab = (lab + '.' if lab else '') + ''.join(c for c, on in zip(MASKS, m[1:]) if on)
    return lab.replace(' ', '_')

def _head(G, e, t):
    c = str(e['clsname']).removeprefix('MaterialExpression'); d = lambda k: G['deep'](t, k)
    sh = G['short']
    if c == 'MaterialFunctionCall': return 'call ' + sh(d('MaterialFunction') or '?')
    if c == 'FunctionInput': return f"input {d('InputName')}"
    if c == 'FunctionOutput': return f"output {d('OutputName') or 'Result'}"
    if c.endswith('Parameter') or 'Parameter' in c:
        dv = next((d(k) for k in ('DefaultValue', 'Texture', 'DefaultValueAsFloat') if d(k) is not None), None)
        return f"param {d('ParameterName')}:{c.replace('Parameter', '') or 'Scalar'}" + (f'={sh(dv)}' if dv is not None else '')
    if c == 'Custom':
        code = ' '.join(str(d('Code') or '').split())
        return 'hlsl "' + code[:80] + ('...' if len(code) > 80 else '') + '"'
    if c == 'Constant': return str(d('R') if d('R') is not None else 0)
    kv = [f'{k}={sh(v)}' for k, v in t.items() if k not in SKIP and not isinstance(v, (dict, list)) and v not in (None, '', 'None')]
    return c + (' {' + ' '.join(kv[:6]) + '}' if kv else '')

def asset(G, argv):
    X, T = G['exports'], G['tags_of']
    main = next((e for e in X if e['outer'] == 0 and str(e['clsname'] or '').startswith(('Material', 'MaterialFunction'))), None)
    if not main: return None
    mc = str(main['clsname'])
    if mc.startswith('MaterialInstance'):
        t = T(main); out = [f"material-instance {main['name']} parent={G['short'](t.get('Parent') or '?')}"]
        for key in ('ScalarParameterValues', 'VectorParameterValues', 'TextureParameterValues', 'StaticSwitchParameters'):
            for p in t.get(key) or []:
                if isinstance(p, dict):
                    nm = G['deep'](p.get('ParameterInfo') or {}, 'Name') or p.get('ParameterName')
                    out.append(f"  {nm} = {G['short'](p.get('ParameterValue'))}")
        print('\n'.join(out)); return True
    exprs = [i for i, e in enumerate(X, 1) if str(e['clsname'] or '').startswith('MaterialExpression') and str(e['clsname']) != 'MaterialExpressionComment']
    if not exprs: return None
    nodes, thru = {}, set()
    for k in exprs:
        e = X[k - 1]; t = T(e)
        outnames = [str(o.get('OutputName') or '') for o in t.get('Outputs') or [] if isinstance(o, dict)]
        ins = []
        for pk, pv in t.items():
            got = []; _inputs(pv, pk, got)
            for lab, inp in got: ins.append((lab, [(inp['_expr'].i, _out_label(G, inp, _outs(G, inp['_expr'].i)))]))
        nodes[k] = dict(name=e['name'].removeprefix('MaterialExpression'), head=_head(G, e, t), ins=ins, outs=outnames or [''])
        if str(e['clsname']) in ('MaterialExpressionReroute', 'MaterialExpressionNamedRerouteUsage'): nodes[k]['thru'] = True
        if str(e['clsname']) in ('MaterialExpressionConstant',): nodes[k]['atom'] = True
        if str(e['clsname']) == 'MaterialExpressionNamedRerouteUsage':   # no input pin: points at its declaration by property
            d_ = getattr(t.get('Declaration'), 'i', 0)
            if d_ > 0: nodes[k]['ins'] = [('', [(d_, '')])]
        if str(e['clsname']) == 'MaterialExpressionNamedRerouteDeclaration':
            nodes[k].update(let=True, name=str(t.get('Name') or e['name']).replace(' ', '_'), head='reroute', outs=[''])
        if str(e['clsname']).endswith('Output'): nodes[k]['ins'] = [('', ss) for _, ss in ins]
    # sinks: the material's own inputs, else function outputs
    root = None
    for e in X:
        if str(e['clsname']) in ('MaterialEditorOnlyData', mc) and (e['outer'] == 0 or str(e['clsname']).endswith('EditorOnlyData')):
            t = T(e); ins = []
            for pk, pv in t.items():
                got = []; _inputs(pv, pk, got)
                ins += [(lab, [(inp['_expr'].i, _out_label(G, inp, _outs(G, inp['_expr'].i)))]) for lab, inp in got if inp['_expr'].i in nodes]
            if ins: root = ('material', ins)
    kind = 'material' if mc == 'Material' else 'material-function'
    if root: nodes[0] = dict(name='Material', head=f"material {main['name']}", ins=root[1], outs=[''])
    sinks = [0] if root else [k for k in exprs if str(X[k - 1]['clsname']).endswith('Output')]   # FunctionOutput, MaterialLayerOutput ...
    if not sinks:
        used0 = {s for n in nodes.values() for _, ss in n['ins'] for s, _ in ss}
        sinks = [k for k in exprs if k not in used0 and nodes[k]['ins']]
    used = {s for n in nodes.values() for _, ss in n['ins'] for s, _ in ss}
    loose = [k for k in exprs if k not in used and k not in sinks and not nodes[k].get('thru')]
    # reuse the object-graph emitter (pass-through + let binding)
    og = __import__('ext_objgraph')
    comments = [' '.join(str(T(e).get('Text') or '').split()) for e in X if str(e['clsname']) == 'MaterialExpressionComment']
    if len(argv) == 2:
        print(f"{kind} {main['name']}: {len(exprs)} expressions" + (f", {len(loose)} not connected to an output" if loose else ''))
        print('outputs: ' + ', '.join(lab for lab, _ in root[1]) if root else 'outputs: ' + ', '.join(nodes[k]['head'] for k in sinks))
        params = sorted({nodes[k]['head'] for k in exprs if nodes[k]['head'].startswith('param ')})
        if params: print('params: ' + ', '.join(p.removeprefix('param ') for p in params))
        for c in [c for c in comments if c][:8]: print(f'; comment: {c[:150]}')
        return True
    print(f"; {kind} {main['name']}")
    for c in [c for c in comments if c]: print(f'; comment: {c[:200]}')
    print('\n'.join(og.emit_resolved(nodes, sinks)))
    return True

def _outs(G, k):
    t = G['tags_of'](G['exports'][k - 1])
    return [str(o.get('OutputName') or '') for o in t.get('Outputs') or [] if isinstance(o, dict)]
