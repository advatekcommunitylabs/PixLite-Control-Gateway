"""Select shared files for the pinned SDK overlay builders."""

import json
from pathlib import Path
import re


CORE = Path(__file__).resolve().parent


def board_sources(board_id: str, target: str) -> list[Path]:
    boards = json.loads((CORE / "boards.json").read_text(encoding="utf-8"))
    modules = json.loads((CORE / "modules.json").read_text(encoding="utf-8"))
    board = boards.get(board_id)
    if not isinstance(board, dict) or board.get("target") != target or board.get("installer") not in ("panel-usb", "esp-web-tools"):
        raise ValueError(f"Missing {target} build profile for {board_id}")

    selected_modules = board.get("modules")
    if not isinstance(selected_modules, list) or not selected_modules:
        raise ValueError(f"Missing shared modules for {board_id}")
    names: list[str] = []
    included: set[str] = set()
    for module in selected_modules:
        spec = modules.get(module) if isinstance(module, str) else None
        if not isinstance(spec, dict):
            raise ValueError(f"Unknown module {module} for {board_id}")
        if module in included:
            raise ValueError(f"Duplicate module {module} for {board_id}")
        sources = spec.get("files")
        requires = spec.get("requires", [])
        if not isinstance(sources, list) or not sources:
            raise ValueError(f"Missing source files for {module} on {board_id}")
        if not isinstance(requires, list) or any(not isinstance(dependency, str) for dependency in requires):
            raise ValueError(f"Invalid prerequisites for {module} on {board_id}")
        for dependency in requires:
            if dependency not in included:
                raise ValueError(f"Module {module} requires {dependency} earlier in {board_id}")
        included.add(module)
        names.extend(sources)

    # The SDKs need distinct basenames because the staging step flattens the files.
    if any(not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9_]+\.[ch]", name) for name in names) or len(set(names)) != len(names):
        raise ValueError(f"Invalid or duplicate shared source for {board_id}")
    files = [CORE / name for name in names]
    for file in files:
        if not file.is_file():
            raise ValueError(f"Shared source {file.name} is missing for {board_id}")
    return files
