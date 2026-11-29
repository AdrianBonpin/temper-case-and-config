#!/usr/bin/env python3
"""Render the Keymap diagram from the live Keymap and the live Physical Layout.

The diagram is a picture *of the firmware's keymap*. Nothing about it is
hand-maintained:

* the Bindings come from ``config/temper.keymap``, the only keymap in the tree;
* the geometry comes from the ``zmk,physical-layout`` node inside
  ``boards/shields/temper/temper.dtsi``, the single source of geometry. keymap-drawer
  reads that node itself (``draw -d <dtsi> -l <node>``); this module never
  re-states a key position, size or rotation. It only *reads* the same file to
  learn the layer names, the layout node name and the key count, so that it can
  prove everything was rendered;
* the four Reserved Layers are named by the keymap's own ``status = "reserved"``
  nodes. keymap-drawer skips those nodes by design (a build without the editor
  never sees them), so they are re-added as "virtual" layers of blank keys --
  which is what they are -- and named after the devicetree nodes they came from.

Every check below fails the whole command rather than publishing a partial
picture. See ``verify_*`` for what "partial" means concretely.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

import yaml
from keymap_drawer.dts import DeviceTree

# The number of Reserved Layers is a spec non-negotiable, not an implementation
# detail: EXTRA_1..EXTRA_4 are how ZMK Studio gains layers at runtime, and a fifth
# would be one more line. A build that silently loses a slot is the regression this
# number catches.
EXPECTED_RESERVED_LAYERS = 4


class DiagramError(RuntimeError):
    """Anything that makes the diagram untrustworthy. Always fails the job."""


@dataclass(frozen=True)
class Layer:
    index: int
    name: str  # the devicetree node name: this is what a maintainer edits
    legend: str  # what keymap-drawer calls it: display-name, else the node name
    status: str | None
    bindings: int

    @property
    def reserved(self) -> bool:
        return self.status == "reserved"


@dataclass(frozen=True)
class Layout:
    node: str
    key_count: int


@dataclass(frozen=True)
class Plan:
    layers: list[Layer]
    layout: Layout

    @property
    def reserved(self) -> list[Layer]:
        return [layer for layer in self.layers if layer.reserved]

    @property
    def bound(self) -> list[Layer]:
        return [layer for layer in self.layers if not layer.reserved]

    @property
    def legends(self) -> list[str]:
        """Layer names in the order the diagram must show them.

        Reserved Layers are appended last, which is only faithful when the keymap
        itself declares them last; ``make_plan`` refuses the other case.
        """
        return [layer.legend for layer in self.bound + self.reserved]


def _parse_keymap(keymap: Path) -> list[Layer]:
    text = keymap.read_text(encoding="utf-8")
    dts = DeviceTree(text, str(keymap))
    parents = dts.get_compatible_nodes("zmk,keymap")
    if len(parents) != 1:
        raise DiagramError(
            f'expected exactly one node with compatible = "zmk,keymap" in {keymap}, found {len(parents)}'
        )

    layers: list[Layer] = []
    for parent in parents:
        for node in parent.children:
            bindings = node.get_phandle_array("bindings") or []
            # Same rule keymap-drawer uses for a layer's name: the display-name the
            # Status Screen shows, else the node name without a layer_/_layer wrapper.
            legend = node.get_string("label|display-name") or node.name.removeprefix(
                "layer_"
            ).removesuffix("_layer")
            layers.append(
                Layer(
                    len(layers),
                    node.name,
                    legend,
                    node.get_string("status"),
                    len(bindings),
                )
            )

    if not layers:
        raise DiagramError(f"{keymap} declares no layers under its zmk,keymap node")
    return layers


def _parse_layout(dtsi: Path) -> Layout:
    text = dtsi.read_text(encoding="utf-8")
    dts = DeviceTree(text, str(dtsi))
    layouts = dts.get_compatible_nodes("zmk,physical-layout")
    if len(layouts) != 1:
        raise DiagramError(
            f'expected exactly one node with compatible = "zmk,physical-layout" in {dtsi}, '
            f"found {len(layouts)}: geometry must be declared once"
        )
    node = layouts[0]
    # keymap-drawer keys its layout map on ``node.label or node.name``; use the same.
    name = node.label or node.name
    chosen = dts.get_chosen_property("zmk,physical-layout")
    if chosen is not None and chosen != name:
        raise DiagramError(
            f"chosen zmk,physical-layout = &{chosen} does not name the only physical layout "
            f"(&{name}) in {dtsi}"
        )
    keys = node.get_phandle_array("keys") or []
    if not keys:
        raise DiagramError(f'physical layout "{name}" in {dtsi} declares no keys')
    return Layout(name, len(keys))


def make_plan(keymap: Path, dtsi: Path) -> Plan:
    """Read both sources and refuse anything the diagram cannot be trusted to show."""
    plan = Plan(_parse_keymap(keymap), _parse_layout(dtsi))

    if not plan.bound:
        raise DiagramError(f"{keymap} declares no layer with Bindings; nothing to draw")

    legends = plan.legends
    if len(set(legends)) != len(legends):
        raise DiagramError(
            f"{keymap} has two layers drawn under the same name ({legends}): they would merge"
        )

    for layer in plan.bound:
        if layer.bindings == 0:
            raise DiagramError(
                f'layer "{layer.name}" has no bindings and is not status = "reserved": '
                "it would vanish from the diagram"
            )
        if layer.bindings != plan.layout.key_count:
            raise DiagramError(
                f'layer "{layer.name}" holds {layer.bindings} Bindings but the physical layout '
                f'"{plan.layout.node}" declares {plan.layout.key_count} keys'
            )

    if plan.reserved:
        first_reserved = plan.reserved[0].index
        stragglers = [
            layer.name for layer in plan.bound if layer.index > first_reserved
        ]
        if stragglers:
            raise DiagramError(
                f'Reserved Layer "{plan.reserved[0].name}" is declared before layer(s) with bindings '
                f"({', '.join(stragglers)}); reserved layers are drawn last, so the diagram would "
                "show them out of order"
            )
    if len(plan.reserved) != EXPECTED_RESERVED_LAYERS:
        raise DiagramError(
            f"expected {EXPECTED_RESERVED_LAYERS} Reserved Layers, found {len(plan.reserved)} "
            f"({', '.join(layer.name for layer in plan.reserved) or 'none'})"
        )

    return plan


def _run(cmd: list[str]) -> None:
    result = subprocess.run(cmd, capture_output=True, text=True, check=False)
    if result.returncode != 0:
        raise DiagramError(
            f"command failed ({result.returncode}): {' '.join(cmd)}\n{result.stderr.strip()}"
        )


def render(plan: Plan, keymap: Path, dtsi: Path, config: Path, work: Path) -> Path:
    """parse -> draw, then prove the result shows every declared layer."""
    parsed = work / "keymap.yaml"
    svg = work / "keymap.svg"
    cli = [sys.executable, "-m", "keymap_drawer", "-c", str(config)]

    parse_cmd = cli + ["parse", "-z", str(keymap), "-o", str(parsed)]
    if plan.reserved:
        parse_cmd += ["--virtual-layers", *[layer.legend for layer in plan.reserved]]
    _run(parse_cmd)

    _run(
        cli
        + ["draw", str(parsed), "-d", str(dtsi), "-l", plan.layout.node, "-o", str(svg)]
    )

    verify_keymap_yaml(plan, parsed)
    verify_svg(plan, svg)
    return svg


def verify_keymap_yaml(plan: Plan, parsed: Path) -> None:
    if not parsed.is_file() or parsed.stat().st_size == 0:
        raise DiagramError(f"keymap-drawer wrote no keymap YAML to {parsed}")
    data = yaml.safe_load(parsed.read_text(encoding="utf-8"))
    layers = data.get("layers") if isinstance(data, dict) else None
    if not isinstance(layers, dict):
        raise DiagramError(f"{parsed} has no layers")

    drawn = list(layers)
    if drawn != plan.legends:
        raise DiagramError(
            f"diagram layers {drawn} do not match the keymap layers {plan.legends}"
        )
    for name, keys in layers.items():
        if len(keys) != plan.layout.key_count:
            raise DiagramError(
                f'layer "{name}" has {len(keys)} keys in the diagram but the physical layout '
                f"declares {plan.layout.key_count}"
            )
    verify_legends(layers)


def verify_legends(layers: dict) -> None:
    """Every Binding must have been understood, not echoed back as raw devicetree.

    keymap-drawer falls back to printing the Binding's source text when it has no legend
    for it, so an undeclared behaviour or a malformed cell count reaches the picture as
    "&mt" instead of failing. That is a picture of the devicetree, not of what the key
    does, so it is refused here: either the Binding is wrong, or the behaviour is new and
    needs a label in the presentation config.
    """
    unresolved = []
    for name, keys in layers.items():
        for index, key in enumerate(keys):
            # A key is a plain string when it carries a single legend, a mapping when it
            # carries several (tap/hold/shifted). Either way an unresolved Binding keeps
            # its leading '&'.
            slots = key.items() if isinstance(key, dict) else (("tap", key),)
            for slot, value in slots:
                if isinstance(value, str) and value.lstrip("(").startswith("&"):
                    unresolved.append(f'"{name}" key {index} {slot} = {value}')
    if unresolved:
        shown = "\n  ".join(unresolved[:10])
        more = (
            f"\n  ... and {len(unresolved) - 10} more" if len(unresolved) > 10 else ""
        )
        raise DiagramError(
            f"keymap-drawer could not interpret {len(unresolved)} Binding(s), so the diagram would "
            f"show devicetree text instead of a key:\n  {shown}{more}\n"
            "Fix the Binding, or label the behaviour under parse_config.raw_binding_map in "
            "scripts/keymap-diagram-config.yml."
        )


_LABEL = re.compile(r'class="label" id="(?P<name>[^"]+)">')


def verify_svg(plan: Plan, svg: Path) -> None:
    """A published diagram must contain every layer, at full width, once."""
    if not svg.is_file():
        raise DiagramError(f"keymap-drawer wrote no SVG to {svg}")
    text = svg.read_text(encoding="utf-8")
    if len(text) < 1000:
        raise DiagramError(
            f"{svg} is {len(text)} bytes, which cannot be a diagram of {len(plan.layers)} layers"
        )
    if not text.lstrip().startswith("<svg") or "viewBox" not in text:
        raise DiagramError(f"{svg} is not an SVG document")

    found = [m.group("name") for m in _LABEL.finditer(text)]
    if found != plan.legends:
        raise DiagramError(
            f"diagram labels {found} do not match the keymap layers {plan.legends}"
        )

    # Each layer's block starts at its label and ends at the next one.
    starts = [m.start() for m in _LABEL.finditer(text)]
    bounds = starts + [len(text)]
    for index, name in enumerate(found):
        block = text[bounds[index] : bounds[index + 1]]
        drawn = block.count("keypos-")
        if drawn != plan.layout.key_count:
            raise DiagramError(
                f'layer "{name}" is drawn with {drawn} keys, expected {plan.layout.key_count} '
                f'(layout "{plan.layout.node}")'
            )


def report(plan: Plan, svg: Path) -> None:
    lines = [
        f"keymap-diagram: layout {plan.layout.node} ({plan.layout.key_count} keys)",
        (
            f"keymap-diagram: {len(plan.layers)} layers "
            f"({len(plan.bound)} with bindings, {len(plan.reserved)} reserved)"
        ),
    ]
    for layer in plan.layers:
        kind = "reserved" if layer.reserved else f"{layer.bindings} bindings"
        lines.append(
            f"keymap-diagram:   {layer.index:>2} {layer.name:<10} drawn as {layer.legend:<8} {kind}"
        )
    lines.append(f"keymap-diagram: wrote {svg}")
    print("\n".join(lines))


def generate(args: argparse.Namespace) -> int:
    keymap, dtsi, config, out = (
        Path(p) for p in (args.keymap, args.dts, args.config, args.out)
    )
    for path in (keymap, dtsi, config):
        if not path.is_file():
            raise DiagramError(f"missing {path}")

    plan = make_plan(keymap, dtsi)
    with tempfile.TemporaryDirectory(prefix="keymap-diagram.") as tmp:
        svg = render(plan, keymap, dtsi, config, Path(tmp))
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(svg, out)
        out.chmod(0o644)
    report(plan, out)
    return 0


def check(args: argparse.Namespace) -> int:
    """Plan-only mode: prove the sources are renderable without writing anything."""
    plan = make_plan(Path(args.keymap), Path(args.dts))
    report(plan, Path("<not written>"))
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    sub = parser.add_subparsers(dest="command", required=True)

    gen = sub.add_parser("generate", help="render the diagram to --out")
    gen.add_argument(
        "--keymap", required=True, help="the live Keymap (config/temper.keymap)"
    )
    gen.add_argument(
        "--dts",
        required=True,
        help="the devicetree holding the zmk,physical-layout node",
    )
    gen.add_argument(
        "--config", required=True, help="keymap-drawer presentation config"
    )
    gen.add_argument("--out", required=True, help="SVG to write")
    gen.set_defaults(func=generate)

    chk = sub.add_parser(
        "check", help="verify the sources are renderable, write nothing"
    )
    chk.add_argument("--keymap", required=True)
    chk.add_argument("--dts", required=True)
    chk.set_defaults(func=check)

    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except DiagramError as error:
        print(f"keymap-diagram: FAILED: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
