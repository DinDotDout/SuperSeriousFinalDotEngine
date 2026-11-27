import json, os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAIN = "src/dot_engine/dot_engine.c"

base_flags = [
    "clang", "-std=c11", "-O0", "-g",
    "-Wall", "-Wextra", "-Wno-override-init", "-Wno-incompatible-pointer-types-discards-qualifiers",
    "-Wdiv-by-zero", "-Wno-unused-function", "-Wno-format-invalid-specifier", "-Wno-format-extra-args", "-Werror=vla", "-fvisibility=hidden",
    "-DDEBUG", "-DDOT_PLATFORM_LINUX",
    "-I", "src/",
    "-I", "src/third_party/vulkan-headers/include",
]

unity_defines = [
    "-Wno-undefined-internal", "-Wno-unused-const-variable",
    "-D_GNU_SOURCE=",
    "-DRGFW_NO_INCLUDE_VULKAN", "-DRGFW_IMPLEMENTATION", "-DRGFWDEF=static inline",
    "-DNK_INCLUDE_FONT_BAKING", "-DNK_PRIVATE", "-DNK_INCLUDE_FIXED_TYPES", "-DNK_INCLUDE_DEFAULT_FONT",
    "-DNK_INCLUDE_DEFAULT_ALLOCATOR", "-DNK_INCLUDE_VERTEX_BUFFER_OUTPUT", "-DNK_IMPLEMENTATION",
    "-DSTB_SPRINTF_STATIC", "-DSTB_SPRINTF_NOUNALIGNED", "-DSTB_SPRINTF_DECORATE(name)=dot_##name",
    "-DSTB_SPRINTF_IMPLEMENTATION",
    "-DRB_BACKEND_VK=", "-DRB_BACKEND_SINGLE=", "-DRENDER_BACKEND_UTILITY_INCLUDE=",
    "-DCGLTF_IMPLEMENTATION", "-DSTB_IMAGE_IMPLEMENTATION",
    "-DDOT_ENGINE_API=__attribute__((visibility(\"default\")))",
]


def include_tree():
    cmd = base_flags + ["-E", "-H", MAIN, "-o", os.devnull]
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        sys.stderr.write(result.stderr)
        sys.exit(1)
    nodes = []
    for line in result.stderr.splitlines():
        dots, _, path = line.partition(" ")
        if not dots or dots.strip(".") or not path.startswith("src/"):
            continue
        nodes.append({"depth": len(dots), "path": path[len("src/"):], "children": []})
    stack = []
    for node in nodes:
        while stack and stack[-1]["depth"] >= node["depth"]:
            stack.pop()
        node["parent"] = stack[-1] if stack else None
        if node["parent"]:
            node["parent"]["children"].append(node)
        stack.append(node)
    return nodes


def is_aggregator(node):
    return node["path"].endswith(".h") and any(child["path"].endswith(".c") for child in node["children"])


def outermost_taken(node, taken):
    result = None
    parent = node["parent"]
    while parent:
        if id(parent) in taken:
            result = parent
        parent = parent["parent"]
    return result


def entry(path, prelude):
    args = base_flags + unity_defines
    for p in prelude:
        args += ["-include", p]
    return {"directory": ROOT, "file": "src/" + path, "arguments": args + ["-c", "src/" + path]}


nodes = include_tree()
entries = [{"directory": ROOT, "file": MAIN, "arguments": base_flags + ["-c", MAIN]}]
prelude = []
taken = set()
seen = set()
for node in nodes:
    path = node["path"]
    first_time = path not in seen
    seen.add(path)
    owner = outermost_taken(node, taken)
    if owner:
        if first_time and not path.startswith("third_party/"):
            entries.append(entry(path, prelude[:owner["prelude_index"]]))
        continue
    if is_aggregator(node):
        continue
    if not first_time:
        continue
    if not path.startswith("third_party/"):
        entries.append(entry(path, prelude))
    node["prelude_index"] = len(prelude)
    prelude.append(path)
    taken.add(id(node))

json.dump(entries, sys.stdout, indent=4)
print()
