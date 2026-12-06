# bpread

Reads Unreal `.uasset` files without the editor and prints the graph logic as short text.
Python 3.8+ standard library only. No engine install, no plugins.

## Use

```
python bpread.py <file.uasset>                  # table of contents: graphs, entries, node counts
python bpread.py <file.uasset> <Graph>          # logic of one graph or function
python bpread.py <file.uasset> <Graph>/<Entry>  # one event inside a graph
python bpread.py <file.uasset> '*'              # everything
python bpread.py <file.uasset> --edges          # raw pin links, for checking the output
```

Start with the table of contents and read only the graph you need. A Blueprint with 1,300 nodes is about
340k tokens as a JSON export; its table of contents is about 1k tokens.

## Example (UE 5.9 Third Person template)

```
$ python bpread.py BP_ThirdPersonCharacter.uasset
class BP_ThirdPersonCharacter : Character
BP_ThirdPersonCharacter.uasset: 40 nodes, 148 pins
Aim (7 nodes)
EventGraph (19 nodes): IA_Move, IA_Look, IA_Jump ...
Move (13 nodes)

$ python bpread.py BP_ThirdPersonCharacter.uasset Move
(fn Move (params X_Axis Y_Axis)
  (self.AddMovementInput WorldDirection=(KismetMathLibrary.GetRightVector ...) ScaleValue=X_Axis)
  ...
```

## What it reads

| Asset | Output |
|---|---|
| Blueprint (actor, component, widget, function library) | events, functions, exec flow, data pins, variables |
| Animation Blueprint | AnimGraph nodes, state machines, states, transition rules |
| Material | expressions, outputs, custom HLSL nodes |
| PCG graph | nodes and edges |
| Niagara, State Tree, Control Rig, Sound Cue, EQS, Dataflow | through the `ext_*.py` files next to `bpread.py` |

## Extending

Drop an `ext_<name>.py` next to `bpread.py`. It may define any of `node_head`, `graph_text`, `asset`,
`toc_entries` (see the comment at the top of `bpread.py`).

## Limits

- Read-only. It does not write assets.
- Output is close to, but not the same as, the engine's Blueprint DSL (UE 5.9 `BlueprintDslToolset`). It cannot be fed back to the engine's Edit tool.
- Checked on UE 5.9 template assets. Unknown or broken input prints one line to stderr and exits with code 2 (`BPREAD_DEBUG=1` keeps the traceback).
