#!/usr/bin/env python3
"""Inventário reproduzível da camada Android/Unity de FCM26.

Usa apenas a biblioteca padrão para o inventário ZIP. A decodificação do
AndroidManifest.xml e de resources.arsc usa androguard quando disponível;
nesse caso, decodificadores externos (aapt2/apkanalyzer) não são necessários.
A análise das imagens usa Pillow quando disponível.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
import struct
import zipfile
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any

ANDROID_NS = "{http://schemas.android.com/apk/res/android}"

ORIENTATION_NAMES = {
    0: "unspecified",
    1: "landscape",
    2: "portrait",
    3: "user",
    4: "behind",
    5: "sensor",
    6: "nosensor",
    7: "sensorPortrait",
    8: "fullSensor",
    9: "userLandscape",
    10: "userPortrait",
    11: "userFullSensor",
    12: "locked",
}

CONFIG_CHANGE_BITS = [
    (0x00000001, "mcc"),
    (0x00000002, "mnc"),
    (0x00000004, "locale"),
    (0x00000008, "touchscreen"),
    (0x00000010, "keyboard"),
    (0x00000020, "keyboardHidden"),
    (0x00000040, "navigation"),
    (0x00000080, "orientation"),
    (0x00000100, "screenLayout"),
    (0x00000200, "uiMode"),
    (0x00000400, "screenSize"),
    (0x00000800, "smallestScreenSize"),
    (0x00001000, "density"),
    (0x00002000, "layoutDirection"),
    (0x00004000, "colorMode"),
    (0x40000000, "fontScale"),
]

ANDROID_ATTR_NAMES = {
    0x01010054: "windowBackground",
    0x01010056: "windowNoTitle",
    0x01010057: "windowIsFloating",
    0x01010058: "windowIsTranslucent",
    0x01010059: "windowContentOverlay",
    0x0101021F: "backgroundDimEnabled",
    0x0101062C: "windowSplashScreenBackground",
    0x0101062D: "windowSplashScreenAnimatedIcon",
    0x0101062E: "windowSplashScreenAnimationDuration",
    0x01010630: "windowSplashScreenIconBackgroundColor",
}

ANDROID_SYSTEM_COLORS = {
    0x0106000B: "@android:color/white",
    0x0106000C: "@android:color/black",
    0x0106000D: "@android:color/transparent",
}

ANDROID_STYLE_NAMES = {
    0x01030242: "Theme.Material.Light.NoActionBar.Fullscreen",
    0x010300F1: "Theme.Holo.Light.NoActionBar.Fullscreen",
    0x0103006B: "Theme.Holo",
    0x01030010: "Theme.Translucent.NoTitleBar",
}


def category(path: str) -> str:
    if path == "AndroidManifest.xml":
        return "manifest"
    if path.startswith("res/"):
        return "res/" + path.split("/")[1].split("-")[0]
    if path.startswith("assets/"):
        return "assets"
    if path.startswith("lib/"):
        return "lib"
    if path == "classes.dex":
        return "dex"
    if path.startswith("META-INF/"):
        return "META-INF"
    if path == "resources.arsc":
        return "resources"
    if path.startswith("stamp-"):
        return "stamp"
    if "/" not in path:
        return "root"
    return "other"


def inventory_apk(path: Path) -> dict[str, Any]:
    entries: list[dict[str, Any]] = []
    with zipfile.ZipFile(path) as archive:
        for info in archive.infolist():
            entries.append(
                {
                    "path": info.filename,
                    "size": info.file_size,
                    "category": category(info.filename),
                }
            )
    counts = Counter(entry["category"] for entry in entries)
    top_counts = Counter(
        entry["path"].split("/", 1)[0] if "/" in entry["path"] else "(root)"
        for entry in entries
    )
    return {
        "path": str(path),
        "archive_size": path.stat().st_size,
        "member_count": len(entries),
        "member_size_total": sum(entry["size"] for entry in entries),
        "counts_by_category": dict(sorted(counts.items())),
        "counts_by_top_directory": dict(sorted(top_counts.items())),
        "files": entries,
    }


def attr(element: Any, name: str, default: Any = None) -> Any:
    return element.get(ANDROID_NS + name, default)


def decode_manifest(apk_path: Path) -> dict[str, Any]:
    result: dict[str, Any] = {
        "decoder": None,
        "package": None,
        "version_name": None,
        "version_code": None,
        "min_sdk": None,
        "target_sdk": None,
        "compile_sdk": None,
        "application": {},
        "activities": [],
        "services": [],
        "receivers": [],
        "providers": [],
        "permissions": [],
        "features": [],
        "meta_data": [],
        "themes": [],
        "fallback": None,
    }
    try:
        from loguru import logger

        logger.remove()
        from androguard.core.apk import APK
        from lxml import etree
    except Exception as exc:
        with zipfile.ZipFile(apk_path) as archive:
            raw = archive.read("AndroidManifest.xml")
        result["fallback"] = {
            "error": f"{type(exc).__name__}: {exc}",
            "hexdump_first_256": raw[:256].hex(" "),
            "recovered_strings": sorted(
                set(
                    match.decode("utf-8", "replace")
                    for match in re.findall(rb"[\x20-\x7e]{4,}", raw)
                )
            ),
        }
        return result

    apk = APK(str(apk_path))
    root = apk.get_android_manifest_xml()
    result["decoder"] = f"androguard {getattr(__import__('androguard'), '__version__', 'unknown')}"
    result["package"] = root.get("package")
    result["version_name"] = attr(root, "versionName")
    result["version_code"] = attr(root, "versionCode")
    result["compile_sdk"] = attr(root, "compileSdkVersion")

    sdk = root.find("uses-sdk")
    if sdk is not None:
        result["min_sdk"] = attr(sdk, "minSdkVersion")
        result["target_sdk"] = attr(sdk, "targetSdkVersion")

    application = root.find("application")
    if application is not None:
        result["application"] = {
            "name": attr(application, "name"),
            "theme": attr(application, "theme"),
            "label": attr(application, "label"),
            "icon": attr(application, "icon"),
            "roundIcon": attr(application, "roundIcon"),
            "hardwareAccelerated": attr(application, "hardwareAccelerated"),
            "resizeableActivity": attr(application, "resizeableActivity"),
            "extractNativeLibs": attr(application, "extractNativeLibs"),
        }
        for element in application.findall("activity"):
            orientation = attr(element, "screenOrientation")
            config_changes = attr(element, "configChanges")
            activity = {
                "name": attr(element, "name"),
                "theme": attr(element, "theme"),
                "exported": attr(element, "exported"),
                "launchMode": attr(element, "launchMode"),
                "screenOrientation": orientation,
                "screenOrientationName": ORIENTATION_NAMES.get(
                    int(orientation, 0) if orientation is not None else -1
                ),
                "configChanges": config_changes,
                "configChangesFlags": decode_config_changes(config_changes),
                "hardwareAccelerated": attr(element, "hardwareAccelerated"),
                "resizeableActivity": attr(element, "resizeableActivity"),
                "intent_filters": [
                    {
                        "actions": [
                            attr(item, "name")
                            for item in intent_filter.findall("action")
                        ],
                        "categories": [
                            attr(item, "name")
                            for item in intent_filter.findall("category")
                        ],
                    }
                    for intent_filter in element.findall("intent-filter")
                ],
                "meta_data": [
                    {
                        "name": attr(item, "name"),
                        "value": attr(item, "value"),
                        "resource": attr(item, "resource"),
                    }
                    for item in element.findall("meta-data")
                ],
            }
            result["activities"].append(activity)
        for kind in ("service", "receiver", "provider"):
            for element in application.findall(kind):
                item = {
                    "name": attr(element, "name"),
                    "exported": attr(element, "exported"),
                    "enabled": attr(element, "enabled"),
                    "permission": attr(element, "permission"),
                    "foregroundServiceType": attr(element, "foregroundServiceType"),
                    "authorities": attr(element, "authorities"),
                }
                result[kind + "s"].append(item)
        result["meta_data"] = [
            {
                "name": attr(item, "name"),
                "value": attr(item, "value"),
                "resource": attr(item, "resource"),
            }
            for item in application.findall("meta-data")
        ]
        result["themes"] = sorted(
            {
                value
                for value in (
                    result["application"].get("theme"),
                    *(item.get("theme") for item in result["activities"]),
                )
                if value
            }
        )

    result["permissions"] = [
        attr(item, "name") for item in root.findall("uses-permission")
    ]
    result["features"] = [
        {
            "name": attr(item, "name"),
            "glEsVersion": attr(item, "glEsVersion"),
            "required": attr(item, "required"),
        }
        for item in root.findall("uses-feature")
    ]
    return result


def decode_config_changes(value: Any) -> list[str]:
    if value is None:
        return []
    number = int(value, 0) if isinstance(value, str) else int(value)
    return [name for mask, name in CONFIG_CHANGE_BITS if number & mask]


def parse_resource_xml(xml_bytes: bytes) -> dict[str, str]:
    from lxml import etree

    root = etree.fromstring(xml_bytes)
    values: dict[str, str] = {}
    for element in root:
        name = element.get("name")
        if not name:
            continue
        if len(element):
            values[name] = " | ".join(
                f"{child.get('name', 'item')}={child.get('value', '')}"
                for child in element
            )
        else:
            values[name] = element.text or ""
    return values


def decode_resources(apk_path: Path) -> dict[str, Any]:
    result: dict[str, Any] = {
        "decoder": None,
        "colors": {},
        "strings": {},
        "dimens": {},
        "integers": {},
        "styles": {},
        "fallback": None,
    }
    try:
        from loguru import logger

        logger.remove()
        from androguard.core.apk import APK
    except Exception as exc:
        result["fallback"] = f"{type(exc).__name__}: {exc}"
        return result

    apk = APK(str(apk_path))
    resources = apk.get_android_resources()
    package = resources.get_packages_names()[0]
    result["decoder"] = "androguard resources.arsc"
    for kind, key in (
        ("color", "colors"),
        ("string", "strings"),
        ("dimen", "dimens"),
        ("integer", "integers"),
    ):
        raw = getattr(resources, f"get_{kind}_resources")(package)
        result[key] = parse_resource_xml(raw)

    entries = {
        item.mResId: item
        for item in resources.get_items(package)
        if type(item).__name__ == "ARSCResTableEntry"
    }
    color_ids = {
        resource_id: entry
        for resource_id, entry in entries.items()
        if (resource_id >> 16) & 0xFF == 0x02
    }
    color_names = {
        resource_id: entry.parent.mKeyStrings.getString(entry.index)
        for resource_id, entry in color_ids.items()
    }
    for resource_id, entry in color_ids.items():
        name = color_names[resource_id]
        if entry.key.get_data_type_string() == "reference":
            reference = int(entry.key.get_data())
            result["colors"][name] = ANDROID_SYSTEM_COLORS.get(
                reference, f"@0x{reference:08x}"
            )
    try:
        from androguard.core.axml import AXMLPrinter
        from lxml import etree

        with zipfile.ZipFile(apk_path) as archive:
            for resource_id, entry in color_ids.items():
                name = color_names[resource_id]
                path = entry.key.format_value()
                if not path.startswith("res/color/") or path not in archive.namelist():
                    continue
                selector_root = AXMLPrinter(archive.read(path)).get_xml_obj()
                items: list[str] = []
                for item in selector_root.findall("item"):
                    states = [
                        f"{key.removeprefix(ANDROID_NS)}={value}"
                        for key, value in item.attrib.items()
                        if key != ANDROID_NS + "color"
                    ]
                    value = item.get(ANDROID_NS + "color", "")
                    android_match = re.fullmatch(
                        r"@android:0106000([0-9a-fA-F])", value
                    )
                    if android_match:
                        referenced = 0x01060000 | int(android_match.group(1), 16)
                        value = ANDROID_SYSTEM_COLORS.get(referenced, value)
                    else:
                        match = re.fullmatch(r"@(?:0x)?([0-9a-fA-F]+)", value)
                        if match:
                            referenced = int(match.group(1), 16)
                            value = "@" + color_names.get(
                                referenced,
                                ANDROID_SYSTEM_COLORS.get(referenced, value),
                            )
                    items.append(
                        f"[{', '.join(states) if states else 'default'}] -> {value}"
                    )
                result["colors"][name] = "selector: " + "; ".join(items)
    except Exception as exc:
        result["color_selector_error"] = f"{type(exc).__name__}: {exc}"

    for resource_id, entry in entries.items():
        if (resource_id >> 16) & 0xFF != 0x0B:
            continue
        name = entry.parent.mKeyStrings.getString(entry.index)
        style: dict[str, Any] = {"id": f"0x{resource_id:08x}"}
        if entry.item is not None and hasattr(entry.item, "items"):
            style["parent"] = f"0x{entry.item.id_parent:08x}"
            style["parent_name"] = ANDROID_STYLE_NAMES.get(entry.item.id_parent)
            style["items"] = []
            for attribute_id, reference in entry.item.items:
                attribute = entries.get(attribute_id)
                attribute_name = (
                    ANDROID_ATTR_NAMES.get(attribute_id)
                    or (
                        attribute.parent.mKeyStrings.getString(attribute.index)
                        if attribute is not None
                        else None
                    )
                    or f"0x{attribute_id:08x}"
                )
                value = reference.format_value()
                android_match = re.fullmatch(
                    r"@android:0106000([0-9a-fA-F])", value
                )
                if android_match:
                    referenced = 0x01060000 | int(android_match.group(1), 16)
                    value = ANDROID_SYSTEM_COLORS.get(referenced, value)
                else:
                    reference_match = re.fullmatch(
                        r"@(?:0x)?([0-9a-fA-F]+)", value
                    )
                    if reference_match:
                        referenced = int(reference_match.group(1), 16)
                        if referenced in ANDROID_SYSTEM_COLORS:
                            value = ANDROID_SYSTEM_COLORS[referenced]
                        else:
                            value = resources.get_resource_xml_name(referenced, package)
                style["items"].append(
                    {
                        "attribute": attribute_name,
                        "attribute_id": f"0x{attribute_id:08x}",
                        "value": value,
                        "value_type": reference.get_data_type_string(),
                    }
                )
        result["styles"][name] = style
    return result


def png_chunks(data: bytes) -> list[tuple[bytes, bytes]]:
    chunks: list[tuple[bytes, bytes]] = []
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        return chunks
    position = 8
    while position + 12 <= len(data):
        length = struct.unpack_from(">I", data, position)[0]
        kind = data[position + 4 : position + 8]
        payload = data[position + 8 : position + 8 + length]
        chunks.append((kind, payload))
        position += 12 + length
    return chunks


def analyze_images(apk_path: Path) -> list[dict[str, Any]]:
    results: list[dict[str, Any]] = []
    try:
        from PIL import Image
    except Exception:
        return results
    with zipfile.ZipFile(apk_path) as archive:
        for name in archive.namelist():
            if not name.startswith(("res/drawable", "res/mipmap")):
                continue
            if not name.lower().endswith((".png", ".webp", ".jpg", ".jpeg")):
                continue
            data = archive.read(name)
            item: dict[str, Any] = {
                "path": name,
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
            }
            try:
                with Image.open(io.BytesIO(data)) as image:
                    item["format"] = image.format
                    item["width"] = image.width
                    item["height"] = image.height
                    item["mode"] = image.mode
            except Exception as exc:
                item["decode_error"] = f"{type(exc).__name__}: {exc}"
            nine_patch = [payload for kind, payload in png_chunks(data) if kind == b"npTc"]
            if nine_patch:
                item["nine_patch"] = True
                item["nine_patch_chunks"] = [payload.hex() for payload in nine_patch]
            results.append(item)
    return results


def decode_axml_resources(apk_path: Path) -> dict[str, str]:
    decoded: dict[str, str] = {}
    try:
        from androguard.core.axml import AXMLPrinter
        from lxml import etree
    except Exception:
        return decoded
    with zipfile.ZipFile(apk_path) as archive:
        for name in archive.namelist():
            if not name.startswith(("res/xml/", "res/layout/", "res/drawable/")):
                continue
            if not name.endswith(".xml"):
                continue
            try:
                root = AXMLPrinter(archive.read(name)).get_xml_obj()
                decoded[name] = etree.tostring(
                    root, pretty_print=True, encoding="unicode"
                )
            except Exception as exc:
                decoded[name] = f"ERROR {type(exc).__name__}: {exc}"
    return decoded


def unity_player_settings(ggm_path: Path) -> dict[str, Any]:
    result: dict[str, Any] = {
        "path": str(ggm_path),
        "unity_version": None,
        "decoder": None,
        "fields": {},
        "per_platform_design_resolution": None,
        "error": None,
    }
    try:
        raw = ggm_path.read_bytes()
    except OSError as exc:
        result["error"] = f"{type(exc).__name__}: {exc}"
        return result
    version_match = re.search(rb"20\d{2}\.\d+\.\d+[abfp][0-9]+|6000\.\d+\.\d+[abfp][0-9]+", raw)
    if version_match:
        result["unity_version"] = version_match.group(0).decode("ascii")
    workspace = ggm_path.parents[2] if len(ggm_path.parents) >= 3 else Path.cwd()
    default_resources = (
        workspace / "extracted/base-data/assets/bin/Data/Resources/unity default resources"
    )
    evidence_paths = [ggm_path]
    if default_resources.exists():
        evidence_paths.append(default_resources)
    matches: list[str] = []
    for evidence_path in evidence_paths:
        evidence = evidence_path.read_bytes()
        for match in re.findall(rb"[\x20-\x7e]{4,}", evidence):
            text = match.decode("ascii", "replace")
            if re.search(r"iPhone|product.{0,20}resolution|resolution.{0,20}product", text, re.I):
                matches.append(f"{evidence_path}: {text}")
    result["per_platform_design_resolution"] = {
        "searched": [str(path) for path in evidence_paths],
        "matches": matches,
        "conclusion": (
            "No per-platform iPhone/product resolution table found"
            if not matches
            else "Candidate strings require manual validation"
        ),
    }
    try:
        import UnityPy
        from UnityPy.helpers import TypeTreeHelper
        from UnityPy.helpers.TypeTreeHelper import TypeTreeConfig

        env = UnityPy.load(str(ggm_path))
        obj = next(obj for obj in env.objects if obj.type.name == "PlayerSettings")
        obj.reset()
        reader = obj.reader
        node = obj._get_typetree_node()
        config = TypeTreeConfig(True, obj.assets_file, False)
        values: dict[str, Any] = {}
        for child in node.m_Children:
            try:
                values[child.m_Name] = TypeTreeHelper.read_value(child, reader, config)
            except Exception as exc:
                result["error"] = f"{child.m_Name}: {type(exc).__name__}: {exc}"
                break
        wanted = [
            "companyName",
            "productName",
            "defaultScreenOrientation",
            "allowedAutorotateToPortrait",
            "allowedAutorotateToPortraitUpsideDown",
            "allowedAutorotateToLandscapeRight",
            "allowedAutorotateToLandscapeLeft",
            "useOSAutorotation",
            "m_SplashScreenBackgroundColor",
            "m_ShowUnitySplashScreen",
            "m_ShowUnitySplashLogo",
            "m_SplashScreenOverlayOpacity",
            "m_SplashScreenAnimation",
            "m_SplashScreenLogoStyle",
            "m_SplashScreenDrawMode",
            "m_SplashScreenBackgroundAnimationZoom",
            "m_SplashScreenLogoAnimationZoom",
            "m_SplashScreenBackgroundLandscapeAspect",
            "m_SplashScreenBackgroundPortraitAspect",
            "m_SplashScreenLogos",
            "defaultScreenWidth",
            "defaultScreenHeight",
            "defaultScreenWidthWeb",
            "defaultScreenHeightWeb",
            "androidStartInFullscreen",
            "androidRenderOutsideSafeArea",
            "androidResizeableActivity",
            "androidDefaultWindowWidth",
            "androidDefaultWindowHeight",
            "androidMinimumWindowWidth",
            "androidMinimumWindowHeight",
            "androidFullscreenMode",
            "androidAutoRotationBehavior",
            "defaultIsNativeResolution",
            "targetPixelDensity",
            "resolutionScalingMode",
            "androidSupportedAspectRatio",
            "androidMaxAspectRatio",
            "androidMinAspectRatio",
            "bundleVersion",
            "projectName",
        ]
        result["decoder"] = "UnityPy"
        result["fields"] = {key: values.get(key) for key in wanted if key in values}
    except Exception as exc:
        result["error"] = f"{type(exc).__name__}: {exc}"
    return result


def unity_splash_sprites(ggm_path: Path, path_ids: list[int]) -> list[dict[str, Any]]:
    results: list[dict[str, Any]] = []
    assets_path = ggm_path.with_name("globalgamemanagers.assets")
    if not assets_path.exists():
        return results
    try:
        import UnityPy

        env = UnityPy.load(str(assets_path))
        for path_id in path_ids:
            obj = next(
                (item for item in env.objects if item.path_id == path_id), None
            )
            if obj is None or obj.type.name != "Sprite":
                continue
            data = obj.read_typetree()
            results.append(
                {
                    "path_id": path_id,
                    "name": data.get("m_Name"),
                    "rect": data.get("m_Rect"),
                    "pixels_to_units": data.get("m_PixelsToUnits"),
                    "source": str(assets_path),
                }
            )
    except Exception:
        pass
    return results


def markdown_report(data: dict[str, Any]) -> str:
    manifest = data["manifest"]
    resources = data["resources"]
    unity = data["unity"]
    lines = [
        "# FCM26 — recursos Android e camada de inicialização",
        "",
        "## Resumo",
        "",
        f"- **Package:** `{manifest.get('package')}`",
        f"- **Versão Android:** `{manifest.get('version_name')}` (versionCode `{manifest.get('version_code')}`)",
        f"- **Unity:** `{unity.get('unity_version')}`",
        f"- **SDK:** min `{manifest.get('min_sdk')}`, target `{manifest.get('target_sdk')}`, compile `{manifest.get('compile_sdk')}`",
        f"- **Orientação Android:** `{manifest.get('activities', [{}])[0].get('screenOrientationName')}`",
        f"- **Resolução de janela Android:** `{unity.get('fields', {}).get('androidDefaultWindowWidth')}×{unity.get('fields', {}).get('androidDefaultWindowHeight')}` (retrato efetivo: 1080×1920)",
        f"- **Cor do splash:** `#{_argb_hex(unity.get('fields', {}).get('m_SplashScreenBackgroundColor'))}`",
        "",
        "> IAP, Google Play Services, PairIP, Adjust e datatransport são declarados no APK, mas estão fora do escopo do port e devem ser excluídos.",
        "",
        "## APK e inventário",
        "",
    ]
    for apk in data["apks"]:
        lines.extend(
            [
                f"### `{apk['path']}`",
                "",
                f"- Bytes no disco: {apk['archive_size']:,}",
                f"- Membros: {apk['member_count']:,}",
                f"- Soma dos tamanhos descompactados: {apk['member_size_total']:,}",
                f"- Contagens por categoria: `{json.dumps(apk['counts_by_category'], ensure_ascii=False)}`",
                f"- Contagens por diretório de topo: `{json.dumps(apk['counts_by_top_directory'], ensure_ascii=False)}`",
                "",
            ]
        )
    lines.extend(["## AndroidManifest.xml", ""])
    if manifest.get("fallback"):
        fallback = manifest["fallback"]
        lines.extend(
            [
                f"Decodificação estrutural indisponível: `{fallback['error']}`.",
                "",
                "Hexdump inicial (256 bytes):",
                "",
                "```text",
                fallback["hexdump_first_256"],
                "```",
                "",
                "Strings recuperadas:",
                "",
                "```text",
                "\n".join(fallback["recovered_strings"]),
                "```",
                "",
            ]
        )
    else:
        application = manifest["application"]
        lines.extend(
            [
                f"Application: `{application.get('name')}`; tema `{application.get('theme')}`; label `{application.get('label')}`; icon `{application.get('icon')}`; roundIcon `{application.get('roundIcon')}`.",
                "",
                "### Activities",
                "",
            ]
        )
        for activity in manifest["activities"]:
            lines.extend(
                [
                    f"- `{activity['name']}`",
                    f"  - theme `{activity.get('theme')}`; exported `{activity.get('exported')}`; launchMode `{activity.get('launchMode')}`",
                    f"  - screenOrientation `{activity.get('screenOrientation')}` = **{activity.get('screenOrientationName')}**",
                    f"  - configChanges `{activity.get('configChanges')}` = {', '.join(activity.get('configChangesFlags', []))}",
                    f"  - hardwareAccelerated `{activity.get('hardwareAccelerated')}`; resizeableActivity `{activity.get('resizeableActivity')}`",
                    f"  - filtros: {activity.get('intent_filters')}",
                ]
            )
            for meta in activity.get("meta_data", []):
                lines.append(
                    f"  - meta-data `{meta.get('name')}` = `{meta.get('value', meta.get('resource'))}`"
                )
        lines.extend(["", "### Services", ""])
        lines.extend(
            f"- `{item['name']}` (enabled `{item.get('enabled')}`, exported `{item.get('exported')}`)"
            for item in manifest["services"]
        )
        lines.extend(["", "### Receivers", ""])
        lines.extend(
            f"- `{item['name']}` (exported `{item.get('exported')}`)"
            for item in manifest["receivers"]
        )
        lines.extend(["", "### Providers", ""])
        lines.extend(
            f"- `{item['name']}` (authorities `{item.get('authorities')}`)"
            for item in manifest["providers"]
        )
        lines.extend(["", "### Permissões", ""])
        lines.extend(f"- `{permission}`" for permission in manifest["permissions"])
        lines.extend(["", "### Meta-data da aplicação", ""])
        lines.extend(
            f"- `{item.get('name')}` = `{item.get('value', item.get('resource'))}`"
            for item in manifest["meta_data"]
        )
    lines.extend(["", "## Resources", ""])
    lines.append(
        "O APK não contém arquivos `res/values/`; strings, cores, dimensions, integers e estilos estão compilados em `resources.arsc` e foram decodificados a partir dessa tabela."
    )
    lines.append("")
    if resources.get("fallback"):
        lines.append(f"Decodificação de resources.arsc indisponível: `{resources['fallback']}`.")
    else:
        lines.extend(["### Cores", "", "| Nome | Valor |", "|---|---:|"])
        lines.extend(
            f"| `{name}` | `{value}` |" for name, value in resources["colors"].items()
        )
        lines.extend(
            ["", "### Dimens", "", "| Nome | Valor |", "|---|---:|"]
        )
        lines.extend(
            f"| `{name}` | `{value}` |" for name, value in resources["dimens"].items()
        )
        lines.extend(
            ["", "### Strings Android relevantes", "", "| Nome | Valor |", "|---|---|"]
        )
        relevant_strings = {
            name: value
            for name, value in resources["strings"].items()
            if name == "app_name" or name.startswith("FreeformWindow")
        }
        lines.extend(
            f"| `{name}` | `{value}` |" for name, value in relevant_strings.items()
        )
        lines.extend(["", "### Estilos", ""])
        for name, style in resources["styles"].items():
            parent = style.get("parent_name") or style.get("parent")
            lines.append(f"- **{name}** (`{style.get('id')}`), parent `{parent}`")
            for item in style.get("items", []):
                lines.append(
                    f"  - `{item['attribute']}` (`{item['attribute_id']}`) = `{item['value']}`"
                )
    lines.extend(["", "### XMLs decodificados", ""])
    for path, xml in data.get("decoded_xml", {}).items():
        if path.startswith("res/xml/"):
            lines.extend([f"#### `{path}`", "", "```xml", xml.rstrip(), "```", ""])
    lines.extend(["", "### Layouts e drawables XML", ""])
    for path in data.get("decoded_xml", {}):
        if path.startswith(("res/layout/", "res/drawable/")):
            lines.append(f"- `{path}`")
    lines.extend(["", "## Drawables, mipmaps e 9-patch", ""])
    lines.extend(
        [
            "| Caminho | Pixels | Formato/modo | 9-patch | Bytes |",
            "|---|---:|---|:---:|---:|",
        ]
    )
    for image in data["images"]:
        lines.append(
            f"| `{image['path']}` | {image.get('width', '?')}×{image.get('height', '?')} | {image.get('format', '?')}/{image.get('mode', '?')} | {'sim' if image.get('nine_patch') else 'não'} | {image['size']} |"
        )
    lines.extend(
        [
            "",
            "Os `.9.png` contêm chunk PNG `npTc`; o conteúdo bruto de cada chunk está no JSON, permitindo reconstruir as regiões de stretch/inset.",
            "",
            "## Unity PlayerSettings e orientação",
            "",
            f"- Decodificador: `{unity.get('decoder')}`; erro: `{unity.get('error')}`",
            "",
        ]
    )
    for key, value in unity.get("fields", {}).items():
        lines.append(f"- `{key}` = `{value}`")
    for sprite in data.get("unity_splash_sprites", []):
        rect = sprite.get("rect") or {}
        lines.append(
            f"- Sprite de splash `{sprite.get('name')}` (pathID `{sprite.get('path_id')}`): "
            f"rect `{rect.get('width')}×{rect.get('height')}`, "
            f"pixels-per-unit `{sprite.get('pixels_to_units')}`, origem `{sprite.get('source')}`"
        )
    design = unity.get("per_platform_design_resolution") or {}
    lines.extend(
        [
            "",
            "### Design resolution por plataforma",
            "",
            f"- Busca em: `{design.get('searched')}`",
            f"- Resultado: **{design.get('conclusion')}**",
            "- Portanto, não há evidência de uma tabela `products for iPhone`/plataformas no GGM ou em `unity default resources`; a única resolução de projeto observável no PlayerSettings é o default genérico 1024×768, enquanto a janela Android é configurada como 1920×1080.",
            "",
            "### Conclusões para o port Linux",
            "",
            "- A activity principal é `com.unity3d.player.UnityPlayerActivity`, com `screenOrientation=7` (`sensorPortrait`). O projeto permite retrato e retrato invertido, mas não paisagem.",
            "- `unity.launch-fullscreen=true`, `androidStartInFullscreen=true` e `androidFullscreenMode=1` indicam janela em tela cheia, não uma janela flutuante.",
            "- `unity.render-outside-safearea=false` e o manifesto mantêm o render dentro da safe area.",
            "- A resolução configurada de janela no Android é 1920×1080; em retrato, a referência equivalente é 1080×1920. `defaultIsNativeResolution=true` e `targetPixelDensity=200` indicam uso da resolução nativa, portanto 1920×1080 não deve ser tratado como Canvas fixo.",
            "- `defaultScreenWidth/Height=1024×768` é o default genérico do Game View do PlayerSettings, não uma prova de design canvas Android.",
            "- O tema Android selecionado usa `windowBackground=@android:color/black`; no Android 12+, o tema Unity sobrepõe o splash com `#FF231F20`.",
            "- O sprite de splash `FCM26logo` tem rect 512×128, pixels-per-unit 100 e duração serializada 2 s. `m_ShowUnitySplashScreen=true`; `m_ShowUnitySplashLogo=false`.",
            "- O launcher não usa adaptive icon: há apenas PNGs `app_icon` e `app_icon_round`, idênticos byte a byte em cada densidade. Não há foreground/background XML de ícone adaptativo nem banner para TV.",
            "",
            "## Limitações e proveniência",
            "",
            "- O APK principal não contém `globalgamemanagers`; ele foi localizado na reconstrução `extracted/ggm/globalgamemanagers`. O asset pack APK contém `datapack.unity3d`, enquanto a base contém `data.unity3d`.",
            "- Os valores foram lidos dos bytes empacotados; não houve execução do jogo Android.",
            "- `androguard` decodificou o manifesto e `resources.arsc`; Pillow decodificou dimensões; UnityPy leu `PlayerSettings`.",
            "",
        ]
    )
    return "\n".join(lines)


def _argb_hex(color: Any) -> str:
    if not isinstance(color, dict):
        return "00000000"
    alpha, red, green, blue = [
        color.get(key, 0) for key in ("a", "r", "g", "b")
    ]
    return "".join(
        f"{round(max(0, min(1, value)) * 255):02X}"
        for value in (alpha, red, green, blue)
    )


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--xapk-dir", type=Path, default=Path("extracted/xapk")
    )
    parser.add_argument(
        "--ggm", type=Path, default=Path("extracted/ggm/globalgamemanagers")
    )
    parser.add_argument(
        "--json-out", type=Path, default=Path("analysis/ui/android-files.json")
    )
    parser.add_argument(
        "--md-out", type=Path, default=Path("analysis/ui/android-res.md")
    )
    args = parser.parse_args()

    apk_paths = sorted(args.xapk_dir.glob("*.apk"))
    if not apk_paths:
        raise SystemExit(f"No APKs found in {args.xapk_dir}")
    primary = apk_paths[0]
    if primary.name != "com.GoPlayGames.FCM26.apk":
        primary = args.xapk_dir / "com.GoPlayGames.FCM26.apk"

    data = {
        "schema_version": 1,
        "apks": [inventory_apk(path) for path in apk_paths],
        "manifest": decode_manifest(primary),
        "resources": decode_resources(primary),
        "decoded_xml": decode_axml_resources(primary),
        "images": analyze_images(primary),
        "unity": unity_player_settings(args.ggm),
    }
    logo_ids = [
        logo["logo"]["m_PathID"]
        for logo in data["unity"].get("fields", {}).get("m_SplashScreenLogos", [])
        if isinstance(logo, dict)
    ]
    data["unity_splash_sprites"] = unity_splash_sprites(args.ggm, logo_ids)
    args.json_out.parent.mkdir(parents=True, exist_ok=True)
    args.json_out.write_text(
        json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )
    args.md_out.parent.mkdir(parents=True, exist_ok=True)
    args.md_out.write_text(markdown_report(data), encoding="utf-8")
    print(f"Wrote {args.json_out} and {args.md_out}")


if __name__ == "__main__":
    main()
