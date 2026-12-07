"""Sound Cue: SoundCueGraphNode -> its USoundNode (SoundNodeWavePlayer, Mixer, Random ...). Graph is a tree read from the root."""
def node_head(G, nd):
    c = nd['cls']
    if c == 'SoundCueGraphNode_Root': return 'output'
    if c != 'SoundCueGraphNode': return None
    r = G['deep'](G['tags_of'](nd['e']), 'SoundNode')
    return G['obj_desc'](r, strip=('SoundNode',), skip=('ChildNodes',)) if r else 'sound-node'
