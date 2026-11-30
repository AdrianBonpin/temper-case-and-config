# Temper

A split, wireless, 36-key keyboard: firmware configuration, a custom case, and the display
that tells its owner what it is doing.

## Language

**Keymap**:
The single authoritative description of what each key does on each layer.
_Avoid_: "keymap file" when what is meant is a copy of one.

**Shadowed Keymap**:
A keymap present in the tree that is never built, because the build gives the configuration
directory's Keymap precedence over the shield's own. Temper had exactly one, and it is gone: the tree
holds one Keymap, `config/temper.keymap`. The term stays because the mechanism has not gone — a
second `*.keymap` placed in the shield's directory would be shadowed exactly as silently as before.
_Avoid_: "the shield keymap", "the other keymap".

**Reserved Layer**:
A layer declared with a reserved status and no bindings. Normal builds ignore it; an editor-
connected build makes it available so a layer can be created at runtime without reflashing.
Load-bearing — removing these removes the ability to add layers.
_Avoid_: "empty layer", "spare layer", "placeholder layer".

**Binding**:
What a key does, expressed as a behaviour plus up to two parameters. This is the unit the editor
edits.
_Avoid_: "keycode" for a binding; "key assignment".

**Keycode**:
A single usage value. In this project a keycode is only ever a parameter of a binding, never a
whole binding — unlike keymaps written for other firmware families, where a keycode string such
as a layer-tap encodes the entire behaviour.
_Avoid_: using "keycode" to mean a behaviour.

**Physical Layout**:
The geometry a keymap is drawn against: where each key sits, how large it is, and how it is
rotated. Declared once, in the shield.
_Avoid_: "layout" unqualified, which is ambiguous with "keymap".

**Central** / **Peripheral**:
The two halves of the split. The central half owns the USB and Bluetooth endpoints and the
editor connection; the peripheral reports its state to it.
_Avoid_: "master"/"slave", "main half", "primary half", "main side".

**Status Screen**:
The single root that a half's firmware draws. Each half supplies its own.
_Avoid_: "the screen", "the display" when a specific one of the two is meant.

**Widget**:
A self-contained drawable registered against firmware events, redrawn on the display work queue.
It is code, not a device tree node.
_Avoid_: "devicetree widget". The panel is declared as a display device; widgets are not nodes.

**Artwork**:
The one-bit image set shipped on the peripheral half, chosen at build time. May be a single image
or a frame sequence.
_Avoid_: "animation" when the piece may be static; "splash" when it is not a boot screen.

**Segmented Fill**:
The battery icon's fill drawn as discrete blocks with gaps, rather than one solid bar, so the icon
outline stays visible at high charge.
_Avoid_: "battery bar".

**Charging Indicator**:
A bolt shown beside the battery percentage. It means USB is supplying power — the hardware has no
charge-status pin, so it does not report charge current or completion.
_Avoid_: "charging state", which implies a measurement this hardware cannot make.

## Relationships

- A **Keymap** holds many layers.
- A **Keymap** layer may be a **Reserved Layer**.
- A layer holds one **Binding** per key.
- A **Binding** carries one behaviour and zero, one or two parameters; a **Keycode** is a
  parameter, never a binding.
- A **Physical Layout** indexes the keys of exactly one **Keymap**.
- Each **Central** and **Peripheral** half has one **Status Screen**.
- A **Status Screen** holds many **Widgets**.
- The **Peripheral** half's **Status Screen** holds one **Artwork**.

## Flagged ambiguities

- **"Keymap generation"** was used to mean producing the keymap from some other source. It does
  not: the keymap is hand-written. The phrase has been split into two separate things — the
  *diagram* of the keymap is generated automatically, and the *layout* is declared once. Neither
  generates the keymap.

- **"Display widget"** suggested a devicetree construct. There is none. The panel is selected
  through a display chooser node; widgets are code that subscribes to firmware events.

- **"Native"** was used to mean both "builds a real macOS application bundle" and "uses native
  platform UI rather than a web view". These are different claims; the first is true of the
  existing client, the second is not. Resolved by naming the second explicitly when it is meant.
