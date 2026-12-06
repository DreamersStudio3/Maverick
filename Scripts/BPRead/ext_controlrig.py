"""Control Rig / RigVM: ControlRigGraphNode is the editor view of a RigVM model node (ModelNodePath). Meaning comes from
the model node (RigVMUnitNode.ResolvedFunctionName, RigVMDispatchNode.TemplateNotation, ...). Pins are '<node>.<pin>'."""
import re
MODEL = ('RigVMUnitNode', 'RigVMDispatchNode', 'RigVMVariableNode', 'RigVMFunctionReferenceNode', 'RigVMFunctionEntryNode',
         'RigVMFunctionReturnNode', 'RigVMAggregateNode', 'RigVMRerouteNode', 'RigVMCollapseNode', 'RigVMCommentNode',
         'RigVMLibraryNode', 'RigVMInvokeEntryNode', 'RigVMBranchNode', 'RigVMIfNode', 'RigVMSelectNode', 'RigVMArrayNode')

def _index(G):
    if '_rigmodel' not in G:
        ix = {}
        for i, e in enumerate(G['exports'], 1):
            if str(e['clsname'] or '') in MODEL: ix.setdefault(e['name'], []).append(i)
        G['_rigmodel'] = ix
        G['_rigpin'] = {(e['outer'], e['name']): i for i, e in enumerate(G['exports'], 1) if str(e['clsname'] or '') == 'RigVMPin'}
    return G['_rigmodel']

def _fn(s):
    s = str(s or '').split('::')[0]
    for p in ('FRigVMFunction_', 'FRigUnit_', 'FRigVMDispatch_', 'F'):
        if s.startswith(p): return s[len(p):]
    return s

def node_head(G, nd):
    if nd['cls'] != 'ControlRigGraphNode': return None
    path = str(G['deep'](G['tags_of'](nd['e']), 'ModelNodePath') or nd['name'])
    for p in nd['pins']:
        if p['name'].startswith(path + '.'): p['name'] = p['name'][len(path) + 1:]
    leaf = re.split(r'[|/]', path)[-1]
    ms = _index(G).get(leaf, [])
    if not ms: return leaf
    e = G['exports'][ms[0] - 1]; c = str(e['clsname']); t = G['tags_of'](e); d = lambda k: G['deep'](t, k)
    if c == 'RigVMRerouteNode': nd['knot'] = True; return 'knot'
    if c == 'RigVMUnitNode': return _fn(d('ResolvedFunctionName') or d('TemplateNotation') or leaf)
    if c == 'RigVMDispatchNode':
        tn = str(d('TemplateNotation') or leaf)
        return tn.split('(')[0].removeprefix('DISPATCH_').removeprefix('RigVMDispatch_')
    if c == 'RigVMVariableNode':
        vp = G['_rigpin'].get((ms[0], 'Variable'))   # hidden model pin holds the variable name
        v = str(G['deep'](G['tags_of'](G['exports'][vp - 1]), 'DefaultValue') or leaf) if vp else leaf
        return ('set ' if nd['exec_in'] else '') + v
    if c == 'RigVMFunctionReferenceNode': return 'call ' + leaf
    if c == 'RigVMFunctionEntryNode': return 'entry'
    if c == 'RigVMFunctionReturnNode': return 'return'
    if c == 'RigVMCollapseNode': return 'collapse ' + leaf
    if c == 'RigVMAggregateNode': return re.sub(r'_\d+$', '', leaf)
    return c.removeprefix('RigVM').removesuffix('Node').lower() + ' ' + leaf
