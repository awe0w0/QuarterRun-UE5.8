"""Strict QuarterRun editor-content audit discovered by PythonAutomationTest.

The file is also intentionally importable by ``Tools/Unreal/validate_content.py``.
Running it as a script writes ``Saved/Reports/ContentAudit.json`` and raises on
any failed check so Unreal's automation process reports a real test failure.
"""

from __future__ import annotations

import json
import gc
import re
import traceback
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Iterable

import unreal


MESH_SPECS = {
    "SM_Player_ArcCore": ("/Game/Meshes/Characters", (90.0, 90.0, 90.0), "MI_Player"),
    "SM_Enemy_Crawler": ("/Game/Meshes/Enemies", (120.0, 90.0, 70.0), "MI_Enemy_Melee"),
    "SM_Enemy_Spitter": ("/Game/Meshes/Enemies", (100.0, 100.0, 110.0), "MI_Enemy_Ranged"),
    "SM_Enemy_Bulwark": ("/Game/Meshes/Enemies", (150.0, 130.0, 160.0), "MI_Enemy_Elite"),
    "SM_Boss_Base": ("/Game/Meshes/Boss", (320.0, 320.0, 120.0), "MI_Boss_Base"),
    "SM_Boss_Arms": ("/Game/Meshes/Boss", (500.0, 500.0, 80.0), "MI_Boss_Base"),
    "SM_Boss_Core": ("/Game/Meshes/Boss", (150.0, 150.0, 150.0), "MI_Boss_Core"),
    "SM_Floor_Tile": ("/Game/Meshes/Environment", (400.0, 400.0, 20.0), "MI_Environment_Floor"),
    "SM_Wall_Segment": ("/Game/Meshes/Environment", (400.0, 50.0, 180.0), "MI_Environment_Wall"),
    "SM_Pillar": ("/Game/Meshes/Environment", (90.0, 90.0, 350.0), "MI_Environment_Wall"),
    "SM_Crystal_Cluster_A": ("/Game/Meshes/Environment", (100.0, 100.0, 180.0), "MI_Crystal"),
    "SM_Crystal_Cluster_B": ("/Game/Meshes/Environment", (160.0, 120.0, 130.0), "MI_Crystal"),
    "SM_Spawn_Gate": ("/Game/Meshes/Environment", (260.0, 80.0, 300.0), "MI_Crystal"),
    "SM_Upgrade_Pedestal": ("/Game/Meshes/Environment", (140.0, 140.0, 100.0), "MI_Pickup"),
    "SM_Energy_Shard": ("/Game/Meshes/VFX", (20.0, 20.0, 45.0), "MI_Pickup"),
    "SM_VFX_Shard": ("/Game/Meshes/VFX", (45.0, 45.0, 45.0), "MI_VFX_Player"),
    "SM_VFX_Ring": ("/Game/Meshes/VFX", (200.0, 200.0, 8.0), "MI_Warning"),
}

MASTER_VERTEX = "/Game/Materials/Master/M_StylizedVertex"
MASTER_PULSE = "/Game/Materials/Master/M_StylizedPulse"
INSTANCE_ROOT = "/Game/Materials/Instances"

INSTANCE_PARENTS = {
    "MI_Player": MASTER_VERTEX,
    "MI_Enemy_Melee": MASTER_VERTEX,
    "MI_Enemy_Ranged": MASTER_VERTEX,
    "MI_Enemy_Elite": MASTER_VERTEX,
    "MI_Boss_Base": MASTER_VERTEX,
    "MI_Boss_Core": MASTER_VERTEX,
    "MI_Environment_Floor": MASTER_VERTEX,
    "MI_Environment_Wall": MASTER_VERTEX,
    "MI_Crystal": MASTER_VERTEX,
    "MI_Pickup": MASTER_PULSE,
    "MI_Warning": MASTER_PULSE,
    "MI_VFX_Player": MASTER_PULSE,
    "MI_VFX_Enemy": MASTER_PULSE,
}

BGM_NAMES = (
    "BGM_Menu",
    "BGM_Atmos",
    "BGM_Drums",
    "BGM_Pulse",
    "BGM_BossLead",
    "BGM_Victory",
)
GAMEPLAY_STEMS = ("BGM_Atmos", "BGM_Drums", "BGM_Pulse", "BGM_BossLead")
SFX_NAMES = (
    "SFX_UI_Hover",
    "SFX_UI_Click",
    "SFX_Player_Shot",
    "SFX_Player_Dash",
    "SFX_Player_Hurt",
    "SFX_Hit",
    "SFX_Crit",
    "SFX_Pickup",
    "SFX_Enemy_Shot",
    "SFX_Boss_Telegraph",
    "SFX_Explosion",
    "SFX_Upgrade",
)

MAP_SPECS = {
    "/Game/Maps/L_MainMenu": "/Script/QuarterRun.QRMainMenuGameMode",
    "/Game/Maps/L_CrystalFoundry": "/Script/QuarterRun.QRGameMode",
}

LEVEL_ASSEMBLER_REFERENCES = (
    "floor_tile_mesh",
    "wall_mesh",
    "pillar_mesh",
    "crystal_a",
    "crystal_b",
    "spawn_gate_mesh",
    "upgrade_pedestal_mesh",
    "floor_material",
    "wall_material",
    "crystal_material",
)

REQUIRED_VECTOR_PARAMETERS = {"BaseColorA", "BaseColorB", "EmissiveColor"}
REQUIRED_SCALAR_PARAMETERS = {
    "EmissiveStrength",
    "Metallic",
    "Roughness",
    "PulseSpeed",
    "PulseAmount",
}
EMISSIVE_INSTANCES = {
    "MI_Player",
    "MI_Enemy_Melee",
    "MI_Enemy_Ranged",
    "MI_Enemy_Elite",
    "MI_Boss_Core",
}


def _utc_now() -> str:
    return datetime.now(timezone.utc).isoformat()


def _project_root() -> Path:
    try:
        return Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    except Exception:  # pragma: no cover - fallback for static tooling
        return Path(__file__).resolve().parents[2]


def _object_path(obj: Any) -> str:
    if obj is None:
        return ""
    try:
        return str(obj.get_path_name())
    except Exception:
        return str(obj)


def _property(obj: Any, name: str, default: Any = None) -> Any:
    try:
        return obj.get_editor_property(name)
    except Exception:
        return getattr(obj, name, default)


def _json_value(value: Any) -> Any:
    if value is None or isinstance(value, (bool, int, float, str)):
        return value
    if isinstance(value, (list, tuple, set)):
        return [_json_value(item) for item in value]
    if isinstance(value, dict):
        return {str(key): _json_value(item) for key, item in value.items()}
    return str(value)


class Audit:
    """Accumulates every failure so one run yields an actionable report."""

    def __init__(self) -> None:
        self.checks: list[dict[str, Any]] = []
        self.errors: list[str] = []

    def check(
        self,
        category: str,
        name: str,
        passed: bool,
        *,
        expected: Any = None,
        actual: Any = None,
        detail: str = "",
    ) -> bool:
        passed = bool(passed)
        record = {
            "category": category,
            "name": name,
            "passed": passed,
            "expected": _json_value(expected),
            "actual": _json_value(actual),
        }
        if detail:
            record["detail"] = detail
        self.checks.append(record)
        if not passed:
            message = f"{category}.{name}"
            if detail:
                message += f": {detail}"
            elif expected is not None or actual is not None:
                message += f": expected {expected!r}, got {actual!r}"
            self.errors.append(message)
        return passed

    def exception(self, category: str, name: str, exc: BaseException) -> None:
        self.check(
            category,
            name,
            False,
            actual=type(exc).__name__,
            detail=f"{type(exc).__name__}: {exc}",
        )


def _load_asset(audit: Audit, path: str, expected_type: type) -> Any:
    exists = unreal.EditorAssetLibrary.does_asset_exist(path)
    audit.check("asset", f"exists:{path}", exists, expected=True, actual=exists)
    if not exists:
        return None
    asset = unreal.load_asset(path)
    valid_type = isinstance(asset, expected_type)
    audit.check(
        "asset",
        f"type:{path}",
        valid_type,
        expected=expected_type.__name__,
        actual=asset.get_class().get_name() if asset else None,
    )
    return asset if valid_type else None


def _dimension_within_tolerance(actual: float, expected: float) -> bool:
    return abs(actual - expected) <= (expected * 0.20 + 0.1)


def _audit_meshes(audit: Audit) -> dict[str, Any]:
    meshes: dict[str, Any] = {}
    static_mesh_editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for name, (directory, expected_size, expected_material) in MESH_SPECS.items():
        path = f"{directory}/{name}"
        mesh = _load_asset(audit, path, unreal.StaticMesh)
        if not mesh:
            continue
        meshes[name] = mesh

        try:
            bounds = mesh.get_bounding_box()
            size = (
                float(bounds.max.x - bounds.min.x),
                float(bounds.max.y - bounds.min.y),
                float(bounds.max.z - bounds.min.z),
            )
            audit.check(
                "mesh",
                f"non_zero_bounds:{name}",
                all(axis > 0.001 for axis in size),
                expected="all axes > 0",
                actual=[round(axis, 3) for axis in size],
            )
            audit.check(
                "mesh",
                f"dimensions_cm:{name}",
                all(
                    _dimension_within_tolerance(actual, expected)
                    for actual, expected in zip(size, expected_size)
                ),
                expected={"size_cm": expected_size, "tolerance": "±20%"},
                actual=[round(axis, 3) for axis in size],
            )
        except Exception as exc:  # noqa: BLE001 - collect full audit
            audit.exception("mesh", f"bounds:{name}", exc)

        try:
            lod_count = int(static_mesh_editor.get_lod_count(mesh))
            vertices = int(mesh.get_num_vertices(0)) if lod_count > 0 else 0
            triangles = int(mesh.get_num_triangles(0)) if lod_count > 0 else 0
            audit.check("mesh", f"lod0:{name}", lod_count >= 1, expected=">= 1", actual=lod_count)
            audit.check(
                "mesh",
                f"render_data:{name}",
                lod_count >= 1 and vertices > 0 and triangles > 0,
                expected="LOD0 vertices and triangles > 0",
                actual={"lods": lod_count, "vertices": vertices, "triangles": triangles},
            )
        except Exception as exc:  # noqa: BLE001
            audit.exception("mesh", f"render_data:{name}", exc)

        try:
            slots = list(_property(mesh, "static_materials", []))
            audit.check(
                "mesh",
                f"material_slot_count:{name}",
                len(slots) == 1,
                expected=1,
                actual=len(slots),
            )
            material = _property(slots[0], "material_interface") if slots else None
            material_path = _object_path(material)
            expected_path = f"{INSTANCE_ROOT}/{expected_material}.{expected_material}"
            audit.check(
                "mesh",
                f"material_assigned:{name}",
                material is not None,
                expected=expected_path,
                actual=material_path,
            )
            audit.check(
                "mesh",
                f"material_identity:{name}",
                material_path == expected_path,
                expected=expected_path,
                actual=material_path,
            )
            is_default = "DefaultMaterial" in material_path or "/Engine/BasicShapes/" in material_path
            audit.check(
                "mesh",
                f"not_default_material:{name}",
                not is_default,
                expected="project material instance",
                actual=material_path,
            )
        except Exception as exc:  # noqa: BLE001
            audit.exception("mesh", f"materials:{name}", exc)

        try:
            collision_count = int(static_mesh_editor.get_simple_collision_count(mesh))
            audit.check(
                "mesh",
                f"simple_collision:{name}",
                collision_count > 0,
                expected="> 0 UCX/simple collision primitives",
                actual=collision_count,
            )
        except Exception as exc:  # noqa: BLE001
            audit.exception("mesh", f"collision:{name}", exc)

        try:
            nanite_enabled = bool(static_mesh_editor.get_nanite_settings(mesh).enabled)
            audit.check(
                "mesh",
                f"nanite_disabled:{name}",
                not nanite_enabled,
                expected=False,
                actual=nanite_enabled,
            )
        except Exception as exc:  # noqa: BLE001
            audit.exception("mesh", f"nanite:{name}", exc)

    audit.check("mesh", "expected_count", len(meshes) == 17, expected=17, actual=len(meshes))
    return meshes


def _parameter_names(material: Any, getter_name: str) -> set[str]:
    getter = getattr(unreal.MaterialEditingLibrary, getter_name)
    return {str(name) for name in getter(material)}


def _audit_materials(audit: Audit) -> dict[str, Any]:
    masters = {
        MASTER_VERTEX: _load_asset(audit, MASTER_VERTEX, unreal.Material),
        MASTER_PULSE: _load_asset(audit, MASTER_PULSE, unreal.Material),
    }
    for path, material in masters.items():
        if not material:
            continue
        try:
            vector_names = _parameter_names(material, "get_vector_parameter_names")
            scalar_names = _parameter_names(material, "get_scalar_parameter_names")
            audit.check(
                "material",
                f"vector_parameters:{path}",
                REQUIRED_VECTOR_PARAMETERS.issubset(vector_names),
                expected=sorted(REQUIRED_VECTOR_PARAMETERS),
                actual=sorted(vector_names),
            )
            audit.check(
                "material",
                f"scalar_parameters:{path}",
                REQUIRED_SCALAR_PARAMETERS.issubset(scalar_names),
                expected=sorted(REQUIRED_SCALAR_PARAMETERS),
                actual=sorted(scalar_names),
            )
        except Exception as exc:  # noqa: BLE001
            audit.exception("material", f"parameters:{path}", exc)

    instances: dict[str, Any] = {}
    for name, expected_parent in INSTANCE_PARENTS.items():
        path = f"{INSTANCE_ROOT}/{name}"
        instance = _load_asset(audit, path, unreal.MaterialInstanceConstant)
        if not instance:
            continue
        instances[name] = instance
        parent_path = _object_path(_property(instance, "parent"))
        expected_object_path = f"{expected_parent}.{expected_parent.rsplit('/', 1)[-1]}"
        audit.check(
            "material",
            f"parent:{name}",
            parent_path == expected_object_path,
            expected=expected_object_path,
            actual=parent_path,
        )
        if name in EMISSIVE_INSTANCES:
            try:
                strength = float(
                    unreal.MaterialEditingLibrary.get_material_instance_scalar_parameter_value(
                        instance, "EmissiveStrength"
                    )
                )
                audit.check(
                    "material",
                    f"positive_emissive:{name}",
                    strength > 0.0,
                    expected="> 0",
                    actual=strength,
                )
            except Exception as exc:  # noqa: BLE001
                audit.exception("material", f"positive_emissive:{name}", exc)

    audit.check(
        "material",
        "master_count",
        sum(material is not None for material in masters.values()) == 2,
        expected=2,
        actual=sum(material is not None for material in masters.values()),
    )
    audit.check(
        "material",
        "instance_count",
        len(instances) == 13,
        expected=13,
        actual=len(instances),
    )
    return {"masters": masters, "instances": instances}


def _sound_duration(sound: Any) -> float:
    value = _property(sound, "duration", None)
    if value is None:
        value = sound.get_duration()
    return float(value)


def _audit_audio(audit: Audit) -> dict[str, Any]:
    sounds: dict[str, Any] = {}
    durations: dict[str, float] = {}
    for name in BGM_NAMES:
        path = f"/Game/Audio/BGM/{name}"
        sound = _load_asset(audit, path, unreal.SoundWave)
        if sound:
            sounds[name] = sound
    for name in SFX_NAMES:
        path = f"/Game/Audio/SFX/{name}"
        sound = _load_asset(audit, path, unreal.SoundWave)
        if sound:
            sounds[name] = sound

    for name, sound in sounds.items():
        try:
            duration = _sound_duration(sound)
            durations[name] = duration
            audit.check(
                "audio",
                f"positive_duration:{name}",
                duration > 0.0,
                expected="> 0 seconds",
                actual=round(duration, 5),
            )
            if name in SFX_NAMES:
                audit.check(
                    "audio",
                    f"sfx_duration:{name}",
                    0.05 <= duration <= 3.0,
                    expected="0.05-3.0 seconds",
                    actual=round(duration, 5),
                )
            elif name == "BGM_Victory":
                audit.check(
                    "audio",
                    "victory_duration",
                    4.0 <= duration <= 6.0,
                    expected="4.0-6.0 seconds",
                    actual=round(duration, 5),
                )
            else:
                audit.check(
                    "audio",
                    f"loop_duration:{name}",
                    abs(duration - 38.4) <= 0.02,
                    expected="38.4 ±0.02 seconds",
                    actual=round(duration, 5),
                )

            channels = int(_property(sound, "num_channels", 0))
            imported_rate = int(_property(sound, "imported_sample_rate", 0))
            audit.check(
                "audio",
                f"stereo:{name}",
                channels == 2,
                expected=2,
                actual=channels,
            )
            audit.check(
                "audio",
                f"sample_rate:{name}",
                imported_rate == 48000,
                expected=48000,
                actual=imported_rate,
            )
            if name.startswith("BGM_"):
                looping = bool(_property(sound, "looping", False))
                audit.check(
                    "audio",
                    f"looping_flag:{name}",
                    looping if name != "BGM_Victory" else not looping,
                    expected=name != "BGM_Victory",
                    actual=looping,
                )
        except Exception as exc:  # noqa: BLE001
            audit.exception("audio", f"metadata:{name}", exc)

    stem_durations = [durations[name] for name in GAMEPLAY_STEMS if name in durations]
    stems_equal = len(stem_durations) == len(GAMEPLAY_STEMS) and (
        max(stem_durations) - min(stem_durations) <= 0.001
    )
    audit.check(
        "audio",
        "gameplay_stems_equal_length",
        stems_equal,
        expected="four gameplay stems with identical duration",
        actual={name: durations.get(name) for name in GAMEPLAY_STEMS},
    )
    audit.check("audio", "expected_count", len(sounds) == 18, expected=18, actual=len(sounds))
    return sounds


def _contains_default_cube(actors: Iterable[Any]) -> list[str]:
    offenders: list[str] = []
    static_class = unreal.StaticMeshComponent.static_class()
    for actor in actors:
        try:
            components = actor.get_components_by_class(static_class)
        except Exception:
            components = []
        for component in components:
            mesh = _property(component, "static_mesh")
            mesh_path = _object_path(mesh)
            if (
                mesh is not None
                and (
                    mesh.get_name() == "SM_Cube"
                    or mesh_path.startswith("/Engine/BasicShapes/Cube.")
                    or mesh_path.endswith("/SM_Cube.SM_Cube")
                )
            ):
                offenders.append(f"{actor.get_actor_label()} -> {mesh_path}")
    return offenders


def _temporary_actor_paths(actors: Iterable[Any]) -> list[str]:
    offenders: list[str] = []
    for actor in actors:
        path = _object_path(actor)
        label = actor.get_actor_label()
        upper_label = label.upper()
        if (
            "/TEMP/" in path.upper()
            or "/ENGINE/TRANSIENT" in path.upper()
            or upper_label.startswith(("TEMP_", "TMP_"))
            or upper_label in {"NEWACTOR", "NEW ACTOR"}
        ):
            offenders.append(f"{label} ({path})")
    return offenders


def _class_path(value: Any) -> str:
    path = _object_path(value)
    script_path = re.search(r"(/Script/[A-Za-z0-9_]+\.[A-Za-z0-9_]+)", path)
    if script_path:
        return script_path.group(1)
    quoted = re.search(r"'([^']+)'", path)
    return quoted.group(1) if quoted else path


def _audit_maps(audit: Audit) -> dict[str, Any]:
    level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    editor_actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    assembler_class = unreal.load_class(None, "/Script/QuarterRun.QRLevelAssembler")
    audit.check(
        "map",
        "level_assembler_class_loaded",
        assembler_class is not None,
        expected="/Script/QuarterRun.QRLevelAssembler",
        actual=_object_path(assembler_class),
    )

    map_results: dict[str, Any] = {}
    for map_path, expected_game_mode in MAP_SPECS.items():
        map_exists = unreal.EditorAssetLibrary.does_asset_exist(map_path)
        audit.check(
            "map",
            f"exists:{map_path}",
            map_exists,
            expected="World asset exists",
            actual=map_exists,
        )
        if not map_exists:
            continue
        current_level = None
        world = None
        game_mode = None
        actors: list[Any] = []
        assemblers: list[Any] = []
        assembler = None
        try:
            level_editor.load_level(map_path)
            current_level = level_editor.get_current_level()
            current_path = _object_path(current_level.get_outermost()) if current_level else ""
            audit.check(
                "map",
                f"loaded:{map_path}",
                current_path == map_path,
                expected=map_path,
                actual=current_path,
            )
            world = editor.get_editor_world()
            game_mode = _property(world.get_world_settings(), "default_game_mode")
            game_mode_path = _class_path(game_mode)
            audit.check(
                "map",
                f"game_mode:{map_path}",
                game_mode_path == expected_game_mode,
                expected=expected_game_mode,
                actual=game_mode_path,
            )

            actors = list(editor_actor.get_all_level_actors())
            actor_class_names = [actor.get_class().get_name() for actor in actors]
            cube_offenders = _contains_default_cube(actors)
            audit.check(
                "map",
                f"no_default_sm_cube:{map_path}",
                not cube_offenders,
                expected=[],
                actual=cube_offenders,
            )
            temporary_actors = _temporary_actor_paths(actors)
            audit.check(
                "map",
                f"no_unbound_temporary_actors:{map_path}",
                not temporary_actors,
                expected=[],
                actual=temporary_actors,
            )

            if map_path.endswith("L_CrystalFoundry"):
                for required_class in ("DirectionalLight", "SkyLight", "PostProcessVolume"):
                    count = actor_class_names.count(required_class)
                    audit.check(
                        "map",
                        f"foundry_actor:{required_class}",
                        count >= 1,
                        expected=">= 1",
                        actual=count,
                    )

                assemblers = (
                    [
                        actor
                        for actor in actors
                        if _class_path(actor.get_class()) == "/Script/QuarterRun.QRLevelAssembler"
                    ]
                    if assembler_class is not None
                    else []
                )
                audit.check(
                    "map",
                    "foundry_level_assembler_count",
                    len(assemblers) == 1,
                    expected=1,
                    actual=len(assemblers),
                )
                if assemblers:
                    assembler = assemblers[0]
                    for reference in LEVEL_ASSEMBLER_REFERENCES:
                        value = _property(assembler, reference)
                        audit.check(
                            "map",
                            f"level_assembler_reference:{reference}",
                            value is not None,
                            expected="non-null asset",
                            actual=_object_path(value),
                        )

            map_results[map_path] = {
                "game_mode": game_mode_path,
                "actor_count": len(actors),
                "actor_classes": sorted(set(actor_class_names)),
            }
        except Exception as exc:  # noqa: BLE001
            audit.exception("map", f"load_and_inspect:{map_path}", exc)
        finally:
            # Never keep a Python wrapper to a UWorld across LoadLevel calls.
            # UE 5.8 treats that as a hard world-leak error. In particular, do
            # not load a .umap as an ordinary asset immediately before loading
            # it into the Level Editor.
            assembler = None
            assemblers = []
            actors = []
            game_mode = None
            world = None
            current_level = None
            gc.collect()
            unreal.SystemLibrary.collect_garbage()

    audit.check("map", "expected_count", len(map_results) == 2, expected=2, actual=len(map_results))
    return map_results


def _asset_data_class_name(asset_data: Any) -> str:
    class_path = getattr(asset_data, "asset_class_path", None)
    if class_path is not None:
        asset_name = getattr(class_path, "asset_name", None)
        if asset_name is not None:
            return str(asset_name)
        return str(class_path)
    return str(getattr(asset_data, "asset_class", ""))


def _audit_registry_hygiene(audit: Audit) -> None:
    try:
        registry = unreal.AssetRegistryHelpers.get_asset_registry()
        assets = list(registry.get_assets_by_path(unreal.Name("/Game"), recursive=True))
        redirectors = [
            str(data.package_name)
            for data in assets
            if "ObjectRedirector" in _asset_data_class_name(data)
        ]
        duplicate_suffixes = [
            str(data.package_name)
            for data in assets
            if re.search(r"_(?:1|2)$", str(data.asset_name))
        ]
        audit.check(
            "registry",
            "no_redirectors",
            not redirectors,
            expected=[],
            actual=redirectors,
        )
        audit.check(
            "registry",
            "no_duplicate_suffix_assets",
            not duplicate_suffixes,
            expected="no asset name ending _1 or _2",
            actual=duplicate_suffixes,
        )
    except Exception as exc:  # noqa: BLE001
        audit.exception("registry", "scan", exc)


def _normalise_map_path(value: Any) -> str:
    text = str(value).replace("\\", "/").strip().strip('"')
    match = re.search(r"(/Game/[^\s\"')]+)", text)
    if match:
        text = match.group(1)
    elif "/Content/" in text:
        text = "/Game/" + text.split("/Content/", 1)[1]
    if text.endswith(".umap"):
        text = text[:-5]
    head, _, leaf = text.rpartition("/")
    if "." in leaf:
        package_name, object_name = leaf.rsplit(".", 1)
        if package_name == object_name:
            text = f"{head}/{package_name}" if head else package_name
    return text


def _packaging_maps_from_config(project_root: Path) -> set[str]:
    maps: set[str] = set()
    for config_name in ("DefaultGame.ini", "DefaultEngine.ini"):
        path = project_root / "Config" / config_name
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for match in re.finditer(r"FilePath\s*=\s*\"?([^\"\)\r\n]+)", text, re.IGNORECASE):
            maps.add(_normalise_map_path(match.group(1)))
    return maps


def _audit_project_configuration(audit: Audit, project_root: Path) -> None:
    packaging_maps: set[str] = set()
    try:
        settings_type = getattr(unreal, "ProjectPackagingSettings")
        packaging = unreal.get_default_object(settings_type)
        for entry in _property(packaging, "maps_to_cook", []):
            file_path = _property(entry, "file_path", entry)
            packaging_maps.add(_normalise_map_path(file_path))
    except Exception as exc:  # noqa: BLE001 - config fallback remains authoritative
        unreal.log_warning(f"QuarterRun packaging settings reflection fallback: {exc}")
    packaging_maps.update(_packaging_maps_from_config(project_root))
    for map_path in MAP_SPECS:
        audit.check(
            "configuration",
            f"packaging_map:{map_path}",
            map_path in packaging_maps,
            expected="included in MapsToCook",
            actual=sorted(packaging_maps),
        )

    game_default_map = ""
    editor_startup_map = ""
    game_instance_class = ""
    try:
        game_maps = unreal.GameMapsSettings.get_game_maps_settings()
        game_default_map = _normalise_map_path(_property(game_maps, "game_default_map", ""))
        editor_startup_map = _normalise_map_path(_property(game_maps, "editor_startup_map", ""))
        game_instance_class = _class_path(_property(game_maps, "game_instance_class", ""))
    except Exception as exc:  # noqa: BLE001
        unreal.log_warning(f"QuarterRun game maps settings reflection fallback: {exc}")

    if (
        game_default_map != "/Game/Maps/L_MainMenu"
        or editor_startup_map != "/Game/Maps/L_MainMenu"
        or game_instance_class != "/Script/QuarterRun.QRGameInstance"
    ):
        config_text = "\n".join(
            path.read_text(encoding="utf-8", errors="replace")
            for path in (
                project_root / "Config" / "DefaultEngine.ini",
                project_root / "Config" / "DefaultGame.ini",
            )
            if path.is_file()
        )
        if game_default_map != "/Game/Maps/L_MainMenu":
            match = re.search(r"^GameDefaultMap\s*=\s*(\S+)", config_text, re.MULTILINE)
            game_default_map = _normalise_map_path(match.group(1)) if match else ""
        if editor_startup_map != "/Game/Maps/L_MainMenu":
            match = re.search(r"^EditorStartupMap\s*=\s*(\S+)", config_text, re.MULTILINE)
            editor_startup_map = _normalise_map_path(match.group(1)) if match else ""
        if game_instance_class != "/Script/QuarterRun.QRGameInstance":
            match = re.search(r"^GameInstanceClass\s*=\s*(\S+)", config_text, re.MULTILINE)
            game_instance_class = _class_path(match.group(1).strip()) if match else ""

    audit.check(
        "configuration",
        "game_default_map",
        game_default_map == "/Game/Maps/L_MainMenu",
        expected="/Game/Maps/L_MainMenu",
        actual=game_default_map,
    )
    audit.check(
        "configuration",
        "editor_startup_map",
        editor_startup_map == "/Game/Maps/L_MainMenu",
        expected="/Game/Maps/L_MainMenu",
        actual=editor_startup_map,
    )
    audit.check(
        "configuration",
        "game_instance_class",
        game_instance_class == "/Script/QuarterRun.QRGameInstance",
        expected="/Script/QuarterRun.QRGameInstance",
        actual=game_instance_class,
    )


def run_asset_integrity_audit(report_filename: str = "ContentAudit.json") -> dict[str, Any]:
    """Run every audit, write the report, and return it without swallowing failures."""

    project_root = _project_root()
    report_path = project_root / "Saved" / "Reports" / report_filename
    report_path.parent.mkdir(parents=True, exist_ok=True)
    started = _utc_now()
    audit = Audit()
    assets: dict[str, Any] = {}

    try:
        assets["meshes"] = _audit_meshes(audit)
        assets["materials"] = _audit_materials(audit)
        assets["audio"] = _audit_audio(audit)
        assets["maps"] = _audit_maps(audit)
        _audit_registry_hygiene(audit)
        _audit_project_configuration(audit, project_root)
    except Exception as exc:  # noqa: BLE001 - ensure a report exists on unexpected API failure
        audit.exception("audit", "unexpected_exception", exc)
        audit.errors.append(traceback.format_exc())

    failed = sum(not check["passed"] for check in audit.checks)
    report = {
        "schema_version": 1,
        "gate": "G10.Content",
        "result": "PASS" if failed == 0 else "FAIL",
        "status": "pass" if failed == 0 else "fail",
        "engine_version": unreal.SystemLibrary.get_engine_version(),
        "project_root": str(project_root),
        "started_utc": started,
        "finished_utc": _utc_now(),
        "summary": {
            "total_checks": len(audit.checks),
            "passed_checks": len(audit.checks) - failed,
            "failed_checks": failed,
            "mesh_assets": len(assets.get("meshes", {})),
            "material_instances": len(assets.get("materials", {}).get("instances", {})),
            "audio_assets": len(assets.get("audio", {})),
            "maps_loaded": len(assets.get("maps", {})),
        },
        "checks": audit.checks,
        "errors": audit.errors,
    }
    report_path.write_text(
        json.dumps(report, indent=2, ensure_ascii=False, allow_nan=False),
        encoding="utf-8",
    )
    unreal.log(f"QuarterRun content audit report: {report_path}")
    if failed:
        unreal.log_error(f"QuarterRun content audit failed with {failed} failed checks")
    else:
        unreal.log("QuarterRun content audit PASS")
    return report


def main() -> None:
    report = run_asset_integrity_audit("ContentAudit.json")
    if report["result"] != "PASS":
        failures = "; ".join(report["errors"][:12])
        raise RuntimeError(
            f"QuarterRun asset integrity audit failed "
            f"({report['summary']['failed_checks']} checks): {failures}"
        )


if __name__ == "__main__":
    main()
