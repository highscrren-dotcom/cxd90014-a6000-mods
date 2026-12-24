#!/usr/bin/env python3
"""Turn OpenMemories Jasmin stubs into Java 6 source.

The stubs are compile-only. They are not packed into the APK: the camera
already has these classes. Jasmin itself is not required.
"""

import os
import sys

PRIMITIVES = {
    "B": "byte",
    "C": "char",
    "D": "double",
    "F": "float",
    "I": "int",
    "J": "long",
    "S": "short",
    "Z": "boolean",
    "V": "void",
}

HIDDEN_ANDROID = {
    "android/net/wifi/IWifiManager",
    "android/net/wifi/p2p/IWifiP2pManager",
}


def parse_type(desc, index):
    kind = desc[index]
    if kind in PRIMITIVES:
        return PRIMITIVES[kind], index + 1
    if kind == "[":
        inner, index = parse_type(desc, index + 1)
        return inner + "[]", index
    if kind == "L":
        end = desc.index(";", index)
        return binary_to_java(desc[index + 1:end]), end + 1
    raise ValueError("bad descriptor at %s" % desc[index:])


def parse_method_descriptor(desc):
    if not desc.startswith("("):
        raise ValueError(desc)
    index = 1
    args = []
    while desc[index] != ")":
        arg, index = parse_type(desc, index)
        args.append(arg)
    ret, index = parse_type(desc, index + 1)
    if index != len(desc):
        raise ValueError(desc)
    return args, ret


def binary_to_java(binary):
    return binary.replace("/", ".").replace("$", ".")


def default_expr(java_type):
    if java_type == "boolean":
        return "false"
    if java_type == "byte":
        return "(byte) 0"
    if java_type == "short":
        return "(short) 0"
    if java_type == "char":
        return "(char) 0"
    if java_type == "int":
        return "0"
    if java_type == "long":
        return "0L"
    if java_type == "float":
        return "0f"
    if java_type == "double":
        return "0d"
    return "(%s) null" % java_type


def return_stmt(java_type):
    if java_type == "void":
        return ""
    return "return %s;" % default_expr(java_type)


def literal(java_type, raw):
    if java_type == "boolean":
        if raw in (None, "0", "false"):
            return "false"
        if raw in ("1", "true"):
            return "true"
    if raw is None:
        return default_expr(java_type)
    if java_type == "java.lang.String":
        return raw
    if java_type == "long" and not raw.endswith(("L", "l")):
        return raw + "L"
    if java_type == "float" and not raw.endswith(("f", "F")):
        return raw + "f"
    if java_type == "double" and not raw.endswith(("d", "D")):
        return raw + "d"
    return raw


class Field(object):
    def __init__(self, flags, name, java_type, raw_value, enum_constant):
        self.flags = flags
        self.name = name
        self.java_type = java_type
        self.raw_value = raw_value
        self.enum_constant = enum_constant


class Method(object):
    def __init__(self, flags, name, args, ret):
        self.flags = flags
        self.name = name
        self.args = args
        self.ret = ret

    @property
    def constructor(self):
        return self.name == "<init>"


class ClassDef(object):
    def __init__(self, binary, flags):
        self.binary = binary
        self.flags = flags
        self.super = "java/lang/Object"
        self.interfaces = []
        self.fields = []
        self.methods = []
        self.children = []

    @property
    def simple(self):
        return self.binary.rsplit("/", 1)[-1].rsplit("$", 1)[-1]

    @property
    def package(self):
        outer = self.binary.split("$", 1)[0]
        return outer.rsplit("/", 1)[0].replace("/", ".")

    @property
    def interface(self):
        return "interface" in self.flags

    @property
    def enum(self):
        return "enum" in self.flags

    @property
    def abstract(self):
        return "abstract" in self.flags or self.interface

    @property
    def constructors(self):
        return [method for method in self.methods if method.constructor]


def parse_file(path):
    current = None
    for raw in open(path, encoding="utf-8", errors="replace"):
        line = raw.strip()
        if not line or line.startswith(";"):
            continue
        if line.startswith(".class "):
            parts = line.split()
            current = ClassDef(parts[-1], parts[1:-1])
        elif line.startswith(".super "):
            current.super = line.split()[-1]
        elif line.startswith(".implements "):
            current.interfaces.append(line.split()[-1])
        elif line.startswith(".field "):
            body, _, value = line.partition("=")
            value = value.strip() or None
            tokens = body.split()
            flags = []
            index = 1
            while index < len(tokens) and tokens[index] in (
                "public", "private", "protected", "static", "final", "enum", "volatile", "transient"
            ):
                flags.append(tokens[index])
                index += 1
            name = tokens[index]
            descriptor = tokens[index + 1]
            java_type, end = parse_type(descriptor, 0)
            if end != len(descriptor):
                raise ValueError(descriptor)
            current.fields.append(Field(flags, name, java_type, value, "enum" in flags))
        elif line.startswith(".method "):
            head, desc = line.split("(", 1)
            desc = "(" + desc
            tokens = head.split()
            flags = []
            index = 1
            while index < len(tokens) and tokens[index] in (
                "public", "private", "protected", "static", "final", "abstract",
                "native", "synchronized", "varargs", "bridge", "synthetic"
            ):
                flags.append(tokens[index])
                index += 1
            name = tokens[index]
            args, ret = parse_method_descriptor(desc)
            current.methods.append(Method(flags, name, args, ret))
        elif line.startswith(".end") or line.startswith(".inner"):
            continue
        else:
            raise ValueError("unknown line in %s: %s" % (path, line))
    return current


def load_stubs(root):
    classes = {}
    for dirpath, _, files in os.walk(root):
        for name in files:
            if name.endswith(".j"):
                item = parse_file(os.path.join(dirpath, name))
                classes[item.binary] = item
    for item in classes.values():
        if "$" not in item.binary:
            continue
        parent = classes[item.binary.rsplit("$", 1)[0]]
        parent.children.append(item)
    for item in classes.values():
        item.children.sort(key=lambda child: child.binary)
    return classes


def has_nullary(item, classes, seen=None):
    if item.interface or item.enum:
        return False
    if any(len(method.args) == 0 for method in item.constructors):
        return True
    if item.constructors:
        return False
    if item.super in ("java/lang/Object", "java/lang/Exception", "java/lang/Enum"):
        return True
    if item.super.startswith("android/") and item.super != "android/view/SurfaceView":
        return True
    if item.super == "android/view/SurfaceView":
        return False
    if seen is None:
        seen = set()
    if item.binary in seen:
        return False
    seen.add(item.binary)
    parent = classes.get(item.super)
    if parent is None:
        return True
    return has_nullary(parent, classes, seen)


def super_call(item, classes):
    parent_binary = item.super
    if item.interface or item.enum:
        return ""
    if parent_binary == "android/view/SurfaceView":
        return "super((android.content.Context) null);"
    if parent_binary.startswith("android/") or parent_binary in ("java/lang/Object", "java/lang/Exception"):
        return ""
    parent = classes.get(parent_binary)
    if parent is None or has_nullary(parent, classes):
        return ""
    ctor = parent.constructors[0]
    args = ", ".join(default_expr(arg) for arg in ctor.args)
    return "super(%s);" % args


def java_super(item):
    if item.interface or item.enum:
        return None
    if item.super == "android/view/SurfaceView":
        return "android.view.SurfaceView"
    if item.super.startswith("android/"):
        return None
    if item.super in ("java/lang/Object", "java/lang/Enum"):
        return None
    return binary_to_java(item.super)


def emit(item, classes, indent):
    pad = "    " * indent
    inner = "    " * (indent + 1)
    kind = kind_line(item, indent)
    extends = []
    super_name = java_super(item)
    if super_name and not item.interface:
        extends.append("extends " + super_name)
    if item.interfaces:
        keyword = "extends" if item.interface else "implements"
        names = ", ".join(binary_to_java(name) for name in item.interfaces)
        extends.append(keyword + " " + names)
    if extends:
        kind += " " + " ".join(extends)
    lines = [kind + " {"]
    if item.enum:
        constants = [field.name for field in item.fields if field.enum_constant]
        if not constants:
            constants = ["UNUSED"]
        extra_fields = [field for field in item.fields if not field.enum_constant]
        extra_methods = [
            method for method in item.methods
            if not method.constructor and method.name not in ("valueOf", "values")
            and "synthetic" not in method.flags and "bridge" not in method.flags
        ]
        body = ", ".join(constants)
        if extra_fields or extra_methods or item.children:
            body += ";"
        lines.append(inner + body)
    else:
        extra_fields = item.fields
        extra_methods = [
            method for method in item.methods
            if not method.constructor and "synthetic" not in method.flags and "bridge" not in method.flags
        ]
    for field in extra_fields:
        lines.append(inner + emit_field(item, field))
    if not item.interface and not item.enum:
        ctors = item.constructors
        call = super_call(item, classes)
        if not ctors and call:
            ctors = [Method(["public"], "<init>", [], "void")]
        for ctor in ctors:
            lines.extend(emit_constructor(item, ctor, call, indent + 1))
    for method in extra_methods:
        lines.extend(emit_method(item, method, indent + 1))
    for child in item.children:
        lines.append(emit(child, classes, indent + 1))
    lines.append(pad + "}")
    return "\n".join(lines)


def kind_line(item, indent):
    pad = "    " * indent
    nested = indent > 0
    if item.enum:
        prefix = "public enum"
    elif item.interface:
        prefix = "public interface"
    else:
        mods = ["public"]
        if item.abstract and "abstract" in item.flags:
            mods.append("abstract")
        if "final" in item.flags and "abstract" not in mods:
            mods.append("final")
        if nested:
            mods.append("static")
        prefix = " ".join(mods) + " class"
    return "%s%s %s" % (pad, prefix, item.simple)


def emit_field(item, field):
    if item.interface:
        mods = "public static final"
    else:
        mods = []
        if "public" in field.flags:
            mods.append("public")
        if "static" in field.flags:
            mods.append("static")
        if "final" in field.flags or "static" in field.flags:
            if "final" in field.flags:
                mods.append("final")
        mods = " ".join(mods)
    if "static" in field.flags or "final" in field.flags or item.interface:
        return "%s %s %s = %s;" % (mods, field.java_type, field.name, literal(field.java_type, field.raw_value))
    return "%s %s %s;" % (mods, field.java_type, field.name)


def emit_constructor(item, method, call, indent):
    pad = "    " * indent
    params = ", ".join("%s a%d" % (arg, index) for index, arg in enumerate(method.args))
    lines = ["%spublic %s(%s) {" % (pad, item.simple, params)]
    if call:
        lines.append(pad + "    " + call)
    lines.append(pad + "}")
    return lines


def emit_method(item, method, indent):
    pad = "    " * indent
    mods = []
    if "public" in method.flags:
        mods.append("public")
    static = "static" in method.flags
    if static:
        mods.append("static")
    abstract = item.interface or ("abstract" in method.flags and item.abstract and "abstract" in item.flags)
    if abstract and not static:
        mods.append("abstract")
    params = ", ".join("%s a%d" % (arg, index) for index, arg in enumerate(method.args))
    signature = "%s%s %s %s(%s)" % (pad, " ".join(mods), method.ret, method.name, params)
    if abstract:
        return [signature + ";"]
    body = return_stmt(method.ret)
    if body:
        return [signature + " {", pad + "    " + body, pad + "}"]
    return [signature + " {", pad + "}"]


def emit_dummy(binary):
    package, _, name = binary.rpartition("/")
    return "package %s;\n\npublic interface %s {\n}\n" % (package.replace("/", "."), name)


def missing_binaries(root, classes):
    import re
    pattern = re.compile(r"L([A-Za-z0-9_/$]+);")
    missing = set()
    for dirpath, _, files in os.walk(root):
        for name in files:
            if not name.endswith(".j"):
                continue
            text = open(os.path.join(dirpath, name), encoding="utf-8", errors="replace").read()
            for match in pattern.finditer(text):
                binary = match.group(1)
                if binary.startswith(("java/", "javax/", "android/")):
                    continue
                if binary not in classes:
                    missing.add(binary)
    return missing


def ensure_type(classes, binary):
    if binary in classes:
        return classes[binary]
    item = ClassDef(binary, ["public"])
    classes[binary] = item
    if "$" in binary:
        parent = ensure_type(classes, binary.rsplit("$", 1)[0])
        parent.children.append(item)
    return item


def write_stubs(classes, out_dir):
    count = 0
    for item in classes.values():
        if "$" in item.binary:
            continue
        package = item.package
        directory = os.path.join(out_dir, package.replace(".", "/"))
        os.makedirs(directory, exist_ok=True)
        text = "package %s;\n\n%s\n" % (package, emit(item, classes, 0))
        path = os.path.join(directory, item.simple + ".java")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(text)
        count += 1
    for binary in sorted(HIDDEN_ANDROID):
        directory = os.path.join(out_dir, os.path.dirname(binary))
        os.makedirs(directory, exist_ok=True)
        path = os.path.join(out_dir, binary + ".java")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(emit_dummy(binary))
        count += 1
    return count


def main():
    if len(sys.argv) != 3:
        print("usage: jasmin_to_java.py STUB_ROOT OUT_DIR", file=sys.stderr)
        return 2
    classes = load_stubs(sys.argv[1])
    for binary in sorted(missing_binaries(sys.argv[1], classes)):
        ensure_type(classes, binary)
    count = write_stubs(classes, sys.argv[2])
    print("wrote %d java files from %d stub classes" % (count, len(classes)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
