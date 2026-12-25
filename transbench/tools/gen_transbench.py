"""gen_transbench.py - synthetic R5900 program -> C with the PS2RC translator, one file per kernel and variant.

    python tools/gen_transbench.py <PS2RC source tree>

Writes gen/<variant>_<kernel>.c (functions named ZN(fn_<guest address>), so one file can be compiled several times
with another symbol prefix and another runtime header), gen/cells.h + cells.mk (every measured cell), gen/expect.h (arguments, expected results, guest instruction
counts, from the independent interpreter in ee.py), rt/<header>/r5900_rt.h (PS2RC runtime header variants).
"""
import concurrent.futures
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PS2RC = os.path.abspath(sys.argv[1])
sys.path[:0] = [HERE, PS2RC]
import ee  # noqa: E402
import program as P  # noqa: E402
from ps2rc import backend_c  # noqa: E402
from ps2rc.analysis.functions import FunctionSet, discover_functions  # noqa: E402
from ps2rc.analysis.width import narrowable  # noqa: E402
from ps2rc.image import Image, Segment  # noqa: E402
from ps2rc.pipeline import patch_rt_header as H, translate as T  # noqa: E402
from ps2rc.pipeline.prepare_gen import instrument_backedges  # noqa: E402

GEN, RT = os.path.join(ROOT, "gen"), os.path.join(ROOT, "rt")
VARIANTS = {"L0": "v0", "L1": "v4", "L2": "v5s3", "L3": "v5s4", "L4": "v5s4y3"}


def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path) and open(path, encoding="utf-8").read() == text:
        return                                            # unchanged: keep the time stamp, make skips it
    open(path, "w", newline="\n", encoding="utf-8").write(text)


def fnv(b):
    h = 0x811C9DC5
    for (w,) in struct.iter_unpack("<I", b):
        h = ((h ^ w) * 0x01000193) & 0xFFFFFFFF
    return h


def reference(prog, mem0):
    """Run every clone twice in the interpreter: {kernel: (v0, memory hash, dynamic count, static count, histogram)}"""
    out = {}
    for name, _fn, args in P.KERNELS:
        res = set()
        for i, A in enumerate(prog[name]):
            code = {A.base + 4 * k: (op, A.lab) for k, op in enumerate(A.ops)}
            mem = bytearray(mem0)
            for _ in range(2):
                cpu = ee.CPU(code, mem)
                for r in range(16, 24):
                    cpu.r[r] = 0x1111111122222222333333330000 + r
                for r, v in zip(("a0", "a1", "a2", "a3"), args(i)):
                    cpu.w(r, v)
                cpu.w("sp", P.STACK)
                saved = list(cpu.r[16:24])
                cpu.run(A.base)
                assert cpu.r[16:24] == saved and cpu.g("sp") == P.STACK, name
                assert len(cpu.touched) >= len([o for o in A.ops if o[0] != "nop"]) - 1, (name, "dead guest code")
                res.add((cpu.g("v0") & 0xFFFFFFFF, bytes(mem[:0xE000]), cpu.n, len(A.ops)))
        assert len(res) == 1, (name, "the clones or the two calls differ")
        v0, m, dyn, stat = res.pop()
        out[name] = (v0, fnv(m), dyn, stat, dict(cpu.hist))
    return out


def image_of(asms, mem0):
    lo = asms[0].base & ~(P.KSTEP - 1)
    hi = lo + P.NCLONES * P.CSTEP
    b = bytearray(hi - lo)
    for A in asms:
        for k, op in enumerate(A.ops):
            struct.pack_into("<I", b, A.base - lo + 4 * k, ee.encode(op, A.base + 4 * k, A.lab))
    segs = [Segment(vaddr=0, filesz=P.RAM, memsz=P.RAM, flags=6, data=bytes(mem0)),
            Segment(vaddr=lo, filesz=hi - lo, memsz=hi - lo, flags=5, data=bytes(b))]
    return Image(path="<transbench>", entry=lo, gp=0, segments=segs, overlay_slots=[]), [(lo, hi)]


def translate(name, asms, mem0, variant):
    img, code = image_of(asms, mem0)
    entries = [A.base for A in asms]
    seeds = entries + [A.lab[x] for A in asms for x in ("mid", "leaf1", "leaf2", "h0", "h1", "h2", "h3") if x in A.lab]
    # only this program's code addresses count as function starts
    fs = discover_functions(img, code, extra_seeds=seeds)
    funcs = {a: f for a, f in fs.functions.items() if a in set(seeds)}
    assert set(funcs) == set(seeds), (name, len(funcs), len(seeds))
    if name == "sw":
        assert all(len(f.jump_tables) == 1 for f in funcs.values()), "switch not recognised"
    plan, livein = {}, None
    if variant != "v0":
        rules = T._PspRules(set())
        res, livein = rules.analyse_program(img, funcs, roots=set())
        wam, wr, _o, _f = T.wide_fixpoint(res, {}, funcs)
        for a, fn in funcs.items():
            plan[a] = narrowable(img, fn, set(funcs), livein, dict(wam), frozenset(wr), abi=True)
    files, unsupported, _todo = backend_c.emit_units(
        img, FunctionSet(funcs, []), "u", per_unit=100000, prefix="Z_", dispatch="Z_disp", lookup=True,
        **T.variant_opts(variant, plan, livein))
    assert not unsupported, unsupported
    head = files["u.h"].replace("#ifndef PS2RC_U_H\n#define PS2RC_U_H\n", "").rsplit("#endif", 1)[0]
    body, nback = instrument_backedges(files["u_000.c"].replace('#include "u.h"\n', ""))
    text = "/* TRANSBENCH %s, back-end %s: synthetic program, translated by PS2RC */\n#include \"zn.h\"\n" % (name, variant)
    # noipa: every guest call stays a real call, as between two of a game's translation units
    text += re.sub(r"^void (Z_fn_[0-9a-f]{8})\(R5900Ctx \*c\);", r"PSB_NOIPA void \1(R5900Ctx *c);", head, flags=re.M) + body
    if name == "ind":                                     # the only kernel with JALR
        text += files["u_tab.c"].replace('#include "u.h"\n', "")
        text += '\n#include "disp.inc"\n'
    text += "\nvoid (*const ZN(%s_tab)[%d])(R5900Ctx *) = {\n" % (name, len(entries))
    text += "".join("    Z_fn_%08x,\n" % a for a in entries) + "};\n"
    text = re.sub(r"\bZ_(fn_[0-9a-f]{8}|disp|rc_lookup)\b", r"ZN(\1)", text)
    return text, livein


def headers():
    src = open(os.path.join(PS2RC, "runtime", "r5900_rt.h"), encoding="utf-8").read()
    base = H.patch(src, "psp", "call", False)
    mb = H.patch(src, "psp", "call", True)
    sets = {"base": base, "mb": mb}
    for tag, lev in (("y", "mb,be"), ("mbk", "mbk,be"), ("mvar", "be"), ("full", "mb"), ("ca2", "mb,be,ca2")):
        sets[tag] = H.patch_y(mb, lev.split(","), "psp")
    y = sets["y"]

    def swap(old, new, count=1):
        assert y.count(old) == count, (old, y.count(old))
        return y.replace(old, new)
    ptr = "#define RMB_PTR(m, b, o) (rmb_base(m, b) + (int32_t)(o))"
    rm = "#define RM_PTR(m, a) ((m).ram + ((uint32_t)(a) & 0x01FFFFFFu))   /* lever mb: constant mask */"
    sets["direct"] = swap(ptr, "/* TRANSBENCH: direct window, guest address + host base, no mask */\n"
                          "static inline uint8_t *tb_base(R5900Mem m, uint32_t b) { uint8_t *p = m.ram + b; "
                          "__asm__(\"\" : \"+r\"(p)); return p; }\n"
                          "#define RMB_PTR(m, b, o) (tb_base(m, b) + (int32_t)(o))").replace(
        rm, "#define RM_PTR(m, a) ((m).ram + (uint32_t)(a))")
    assert rm not in sets["direct"]
    # as PS2RC's trapping accessors: compare with the end of RAM, everything above it goes to a slow path
    sets["check"] = swap(ptr, "/* TRANSBENCH: bounds check on every access, out-of-line slow path */\n"
                         "extern uint32_t tb_ram_end; uint8_t *tb_slow(uint32_t a);\n"
                         "static inline uint8_t *tb_chk(R5900Mem m, uint32_t a) { "
                         "return __builtin_expect(a < tb_ram_end, 1) ? m.ram + a : tb_slow(a); }\n"
                         "#define RMB_PTR(m, b, o) tb_chk(m, (uint32_t)(b) + (uint32_t)(int32_t)(o))")
    f5 = "static inline float F5(uint32_t raw) { return u2f(f_in5(raw)); }"
    i5 = "static inline uint32_t f_in5(uint32_t x) {"
    sets["noclamp"] = swap(i5, "static inline uint32_t f_in5(uint32_t x) { return x; }   /* TRANSBENCH: no clamp */\n"
                           "static inline uint32_t f_in5_unused(uint32_t x) {")
    sets["branchy"] = swap(i5, "static inline uint32_t f_in5(uint32_t x) { return f_in(x); }   /* TRANSBENCH */\n"
                           "static inline uint32_t f_in5_unused(uint32_t x) {")
    sets["outline"] = swap(i5, "uint32_t tb_clamp(uint32_t x);\nstatic inline uint32_t f_in5(uint32_t x) "
                           "{ return tb_clamp(x); }   /* TRANSBENCH: out of line */\n"
                           "static inline uint32_t f_in5_unused(uint32_t x) {")
    assert f5 in y
    be = "#define RC_BACKEDGE_AT(c, a) do { if"
    sets["nobe"] = swap(be, "#define RC_BACKEDGE_AT(c, a) do { } while (0)\n#define TB_UNUSED_BE(c, a) do { if")
    for tag, text in sets.items():
        put(os.path.join(RT, tag, "r5900_rt.h"), text)


# ---------------------------------------------------------------- L5: arguments and result in host registers
def host_args(text, livein):
    """The L4 text with the guest's a0-a3 / v0 as C arguments / result (the context keeps everything else, sp included).
    A direct call passes the registers the callee reads, an indirect one all four (a2 / a3 keep the entry values, as a
    translator without knowledge of the callee has to). t0-t3 stay in the context. Assumes 32-bit arguments."""
    live = {a: [r for r in range(4, 8) if livein[a] >> r & 1] for a in livein}
    indirect = "ZN(disp)(c, t_)" in text
    out, cur = [], None
    for ln in text.split("\n"):
        m = re.match(r"^(PSB_NOIPA )?void ZN\(fn_([0-9a-f]{8})\)\(R5900Ctx \*c\)(;?)$", ln)
        if m:
            a = int(m.group(2), 16)
            regs = [4, 5, 6, 7] if indirect else live[a]
            ln = "%sint32_t ZN(fn_%08x)(R5900Ctx *c%s)%s" % (m.group(1) or "", a, "".join(
                ", int32_t p%d" % r for r in regs), m.group(3))
            cur = None if m.group(3) else regs
        elif cur is not None and ln == "}":
            cur = None
        elif cur is not None:
            for r in cur:
                ln = ln.replace(" r%d = (int32_t)c->r[%d].d[0]" % (r, r), " r%d = p%d" % (r, r))
                ln = ln.replace(" r%d = c->r[%d].d[0]" % (r, r), " r%d = (uint64_t)(int64_t)p%d" % (r, r))
            if re.match(r"    u?int(32|64)_t r\d+ = ", ln):
                ln = re.sub(r" r2 = [^,;]*", " r2 = 0", ln)
                if indirect and ln.startswith("    int32_t"):
                    ln = ln.replace("    int32_t", "    int32_t r6 = p6, r7 = p7,", 1)
            else:
                ln = re.sub(r"c->r\[[24567]\]\.[dw]\[0\] = [^;]*; ?", "", ln)
                ln = re.sub(r"ZN\(fn_([0-9a-f]{8})\)\(c\); r2 = [^;]*;", lambda m: "r2 = ZN(fn_%s)(c%s);" % (
                    m.group(1), "".join(", r%d" % r for r in live[int(m.group(1), 16)])), ln)
                ln = re.sub(r"ZN\(disp\)\(c, t_\); r2 = [^;]*;", "r2 = (uint64_t)(int64_t)ZN(disp5)(c, (int32_t)r4, (int32_t)r5, r6, r7, t_);", ln)
                ln = re.sub(r"\breturn;", "return (int32_t)r2;", ln)
        out.append(ln)
    t = "\n".join(out).replace("void ZN(disp)(R5900Ctx *c, uint32_t guest_addr);",
                               "int32_t ZN(disp5)(R5900Ctx *c, int32_t, int32_t, int32_t, int32_t, uint32_t t);")
    t = re.sub(r"\{(0x[0-9a-f]{8}u), (ZN\(fn_[0-9a-f]{8}\))\}", r"{\1, (rc_fn)\2}", t)
    t = re.sub(r"void \(\*const (ZN\(\w+_tab\)\[\d+\])\)\(R5900Ctx \*\)", r"void *const \1", t)
    assert "c->r[4]" not in t and "c->r[2]" not in t
    return "#define TB_L5 1\n" + t


# ---------------------------------------------------------------- own templates
HEAD = '/* TRANSBENCH template "%s" (not PS2RC output) */\n#include "zn.h"\n#include "r5900_rt.h"\n'


def table(name, fns):
    return "\nvoid *const ZN(%s_tab)[%d] = {\n%s};\n" % (name, len(fns), "".join("    %s,\n" % f for f in fns))


def tpl_vcopy(asms):
    """copy, 128-bit values in VFPU registers: LQ = lv.q, SQ = sv.q; everything else as L4"""
    o = [HEAD % "vcopy"]
    for i in range(len(asms)):
        o.append("PSB_NOIPA void ZN(f%d)(R5900Ctx *c)\n{\n    int32_t r4 = (int32_t)c->r[4].d[0], r5 = (int32_t)c->r[5].d[0], r6 = 8;\n"
                 "    const R5900Mem m_ = {c->ram, c->ram_mask};\nL:;\n" % i)
        o.append("    { const uint8_t *p = rmb_base(m_, (uint32_t)r4);\n" + "".join(
            '      __asm__ volatile("lv.q C%d00, %d(%%0)" : : "r"(p) : "memory");\n' % (k, 16 * k) for k in range(4)) + "    }\n")
        o.append("    r6 = r6 - 1;\n    { uint8_t *p = rmb_base(m_, (uint32_t)r5);\n" + "".join(
            '      __asm__ volatile("sv.q C%d00, %d(%%0)" : : "r"(p) : "memory");\n' % (k, 16 * k) for k in range(4)) + "    }\n")
        o.append("    r4 += 64; r5 += 64;\n    if (r6 != 0) { RC_BACKEDGE_AT(c, 0x%08xu); goto L; }\n"
                 "    c->r[2].d[0] = (uint64_t)(int64_t)r5;\n}\n" % (asms[i].base + 4))
    return "".join(o) + table("copy", ["ZN(f%d)" % i for i in range(len(asms))])


def tpl_mmiw(asms):
    """mmi, every 128-bit register as four 32-bit locals, one C expression per lane (no context, no lane loops)"""
    lane = {"paddw": "(uint32_t){a}+(uint32_t){b}", "psubw": "(uint32_t){a}-(uint32_t){b}", "pand": "{a}&{b}",
            "pxor": "{a}^{b}", "pcgtw": "-(uint32_t)((int32_t){a}>(int32_t){b})",
            "pmaxw": "(uint32_t)((int32_t){a}>(int32_t){b}?(int32_t){a}:(int32_t){b})"}
    o = [HEAD % "mmiw"]
    for i, A in enumerate(asms):
        o.append("PSB_NOIPA void ZN(f%d)(R5900Ctx *c)\n{\n    int32_t a0 = (int32_t)c->r[4].d[0], a1 = (int32_t)c->r[5].d[0], a2 = 4;\n"
                 "    const R5900Mem m_ = {c->ram, c->ram_mask};\n    uint32_t %s;\nL:;\n" % (
                     i, ", ".join("t%d_%d" % (r, k) for r in range(8) for k in range(4))))
        for op in A.ops:
            m, x = op[0], op[1:]
            if m == "lq":
                o.append("    " + " ".join("%s_%d = rmb_lw(m_, (uint32_t)%s, %d);" % (x[0], k, x[2], x[1] + 4 * k) for k in range(4)))
            elif m == "sq":
                o.append("    " + " ".join("rmb_sw(m_, (uint32_t)%s, %d, %s_%d);" % (x[2], x[1] + 4 * k, x[0], k) for k in range(4)))
            elif m == "psllw":
                o.append("    " + " ".join("%s_%d = %s_%d << %d;" % (x[0], k, x[1], k, x[2]) for k in range(4)))
            elif m in ("pextlw", "pcpyld"):
                src = [(x[2], 0), (x[1], 0), (x[2], 1), (x[1], 1)] if m == "pextlw" else [(x[2], 0), (x[2], 1), (x[1], 0), (x[1], 1)]
                o.append("    { uint32_t " + ", ".join("q%d = %s_%d" % ((k,) + s) for k, s in enumerate(src)) + "; "
                         + " ".join("%s_%d = q%d;" % (x[0], k, k) for k in range(4)) + " }")
            elif m in lane:
                o.append("    " + " ".join("%s_%d = %s;" % (x[0], k, lane[m].format(a="%s_%d" % (x[1], k), b="%s_%d" % (x[2], k)))
                                           for k in range(4)))
        o.append("    a2--; a0 += 32; a1 += 32;\n    if (a2 != 0) { RC_BACKEDGE_AT(c, 0x%08xu); goto L; }\n"
                 "    c->r[2].d[0] = (uint64_t)(int64_t)a1;\n}\n" % (A.base + 4))
    return "\n".join(o) + table("mmi", ["ZN(f%d)" % i for i in range(len(asms))])


def tpl_tramp(asms):
    """call, with `jr ra` through the dispatcher: a guest function ends at every call, each piece returns the next guest
    address and a loop looks it up (direct-mapped cache). All guest state, the stack saves included, in memory."""
    o = [HEAD % "tramp", "typedef uint32_t (*blk)(R5900Ctx *c);\n#define R(n) (*(int32_t *)&c->r[n].d[0])\n"
         "#define SET(n, v) (c->r[n].d[0] = (uint64_t)(int64_t)(int32_t)(v))\n"
         "#define M const R5900Mem m_ = {c->ram, c->ram_mask}\n#define SPILL(n, o) rmb_sq(m_, (uint32_t)sp, o, &c->r[n])\n"
         "#define FILL(n, o) rmb_lq(m_, (uint32_t)sp, o, &c->r[n])\n"]
    tab, runs = [], []
    for i, A in enumerate(asms):
        a, L = A.base, A.lab
        jals = [A.base + 4 * k for k, op in enumerate(A.ops) if op[0] == "jal"]
        r1, r2, r3 = [j + 8 for j in jals]                # return addresses: root <- mid, mid <- leaf1, mid <- leaf2
        b = [(a, "int32_t sp = R(29) - 64; M; SPILL(16, 0); SPILL(17, 16); SPILL(18, 32); rmb_sd(m_, sp, 48, c->r[31].d[0]); SET(29, sp);"
                 " SET(16, R(4)); SET(17, 4); SET(18, 0); SET(5, 4); SET(6, 0); SET(31, 0x%xu); return 0x%xu;" % (r1, L["mid"])),
             (r1, "int32_t s1 = R(17) - 1, s0 = R(16) + 16; SET(18, R(18) + R(2)); SET(17, s1); SET(16, s0);"
                  " if (s1 > 0) { RC_BACKEDGE_AT(c, 0x%xu); SET(4, s0); SET(5, s1); SET(6, R(18)); SET(31, 0x%xu); return 0x%xu; }"
                  " int32_t sp = R(29); M; SET(2, R(18)); FILL(16, 0); FILL(17, 16); FILL(18, 32); c->r[31].d[0] = rmb_ld(m_, sp, 48);"
                  " SET(29, sp + 64); return R(31);" % (L["loop"], r1, L["mid"])),
             (L["mid"], "int32_t sp = R(29) - 48; M; SPILL(16, 0); SPILL(17, 16); rmb_sd(m_, sp, 32, c->r[31].d[0]); SET(29, sp);"
                        " SET(16, R(4)); SET(17, R(6)); SET(31, 0x%xu); return 0x%xu;" % (r2, L["leaf1"])),
             (r2, "SET(4, R(16)); SET(5, R(2)); SET(6, R(17)); SET(31, 0x%xu); return 0x%xu;" % (r3, L["leaf2"])),
             (r3, "int32_t sp = R(29); M; FILL(16, 0); FILL(17, 16); c->r[31].d[0] = rmb_ld(m_, sp, 32); SET(29, sp + 48); return R(31);"),
             (L["leaf1"], "M; SET(2, (rmb_lw(m_, R(4), 0) + (R(5) << 2)) ^ R(6)); return R(31);"),
             (L["leaf2"], "M; int32_t t = rmb_lw(m_, R(4), 4) - R(5); rmb_sw(m_, R(4), 8, t); SET(2, t + R(6)); return R(31);")]
        for addr, body in b:
            o.append("static PSB_NOIPA uint32_t ZN(b_%08x)(R5900Ctx *c) { %s }\n" % (addr, body))
            tab.append(addr)
        runs.append(a)
    tab.sort()
    o.append("static const struct { uint32_t a; blk f; } T[%d] = {\n%s};\n" % (len(tab), "".join(
        "    {0x%08xu, ZN(b_%08x)},\n" % (x, x) for x in tab)))
    o.append("static struct { uint32_t a; blk f; } D[2048];\n"
             "static PSB_NOIPA blk ZN(miss)(uint32_t a, unsigned k)\n{\n    unsigned lo = 0, hi = %d;\n"
             "    while (lo < hi) { unsigned m = (lo + hi) / 2; if (T[m].a < a) lo = m + 1; else hi = m; }\n"
             "    D[k].a = a; D[k].f = T[lo].f; return T[lo].f;\n}\n"
             "static PSB_NOIPA void ZN(loop)(R5900Ctx *c, uint32_t pc)\n{\n    R(31) = 0;\n    do {\n"
             "        unsigned k = ((pc >> 2) ^ (pc >> 13)) & 2047;\n"
             "        blk f = __builtin_expect(D[k].a == pc, 1) ? D[k].f : ZN(miss)(pc, k);\n        pc = f(c);\n    } while (pc);\n}\n" % len(tab))
    for i, a in enumerate(runs):
        o.append("static PSB_NOIPA void ZN(r%d)(R5900Ctx *c) { ZN(loop)(c, 0x%xu); }\n" % (i, a))
    return "".join(o) + table("call", ["ZN(r%d)" % i for i in range(len(runs))])


def native(k, name):
    o = ['/* TRANSBENCH native C floor: %s */\n#include "zn.h"\n#include "native.h"\n' % name]
    for i in range(P.NCLONES):
        o.append("#define NK %d\n#define NM(x) ZN(x##_%d)\n#include \"native/kernels.inc\"\n#undef NK\n" % (k, i))
    return "".join(o) + table(name, ["ZN(%s_%d)" % (name, i) for i in range(P.NCLONES)])


# ---------------------------------------------------------------- the measured cells
CTX, HOST, NATIVE = 0, 1, 2
ALL = P.NAMES


def cells():
    """(group, variant, kernel, source file, header set, extra flags, kind)"""
    o = []
    hdr = {"L0": "base", "L1": "base", "L2": "base", "L3": "mb", "L4": "y"}
    for v in ("L0", "L1", "L2", "L3", "L4"):
        o += [("ladder", v, k, "%s_%s.c" % (v, k), hdr[v], "", CTX) for k in ALL]
    o += [("ladder", "L5", k, "L5_%s.c" % k, "y", "", HOST) for k in ("call", "ind")]
    o += [("ladder", "N", k, "N_%s.c" % k, "y", "", NATIVE) for k in ALL]
    sub = lambda g, v, h, ks, fl="": o.extend((g, v, k, "L4_%s.c" % k, h, fl, CTX) for k in ks)    # noqa: E731
    mem = ("list", "upd", "copy", "i64")
    sub("address", "mvar", "mvar", mem)
    sub("address", "mconst", "mbk", mem)
    sub("address", "check", "check", mem)
    sub("address", "direct", "direct", mem)
    o.append(("quad", "vcopy", "copy", "T_vcopy.c", "y", "", CTX))
    o.append(("quad", "words", "mmi", "T_mmiw.c", "y", "", CTX))
    for v in ("noclamp", "branchy", "outline", "ca2"):
        sub("clamp", v, v, ("mtx", "fpb"))
    sub("backedge", "none", "nobe", ("list", "copy", "sw"))
    sub("backedge", "full", "full", ("list", "copy", "sw"))
    sub("branch", "nolikely", "y", ("list", "upd", "fpb", "sw"), "-mno-branch-likely")
    sub("dispatch", "bsearch", "y", ("ind",), "-DTB_DISP=1")
    sub("dispatch", "flat", "y", ("ind",), "-DTB_DISP=2")
    o.append(("return", "tramp", "call", "T_tramp.c", "y", "", CTX))
    sub("flags", "Os", "y", ALL, "-Os")
    return o


def write_cells():
    c = cells()
    mk, h = ["CELL_OBJS ="], ["/* generated: every measured cell */"]
    for i, (g, v, k, src, hdr, fl, kind) in enumerate(c):
        n = "%s_%s" % (v, k)
        mk.append("CELL_OBJS += obj/%s.o" % n)
        mk.append("obj/%s.o: gen/%s rt/%s/r5900_rt.h zn.h disp.inc native.h native/kernels.inc\n"
                  "\t@mkdir -p obj\n\t$(CC) -DZP=%s -Irt/%s $(CELL_CFLAGS) %s -c $< -o $@" % (n, src, hdr, n, hdr, fl))
        h.append("CELL(%s, %s, %s, %d, %d)" % (g, v, k, P.NAMES.index(k), kind))
    put(os.path.join(GEN, "cells.mk"), "\n".join(mk) + "\n")
    put(os.path.join(GEN, "cells.h"), "\n".join(h) + "\n")
    return len(c)


def job(a):
    tag, name = a
    prog, mem0 = P.build()
    text, livein = translate(name, prog[name], mem0, VARIANTS[tag])
    put(os.path.join(GEN, "%s_%s.c" % (tag, name)), text)
    if tag == "L4" and name in ("call", "ind"):
        put(os.path.join(GEN, "L5_%s.c" % name), host_args(text, livein))


def main():
    prog, mem0 = P.build()
    ref = reference(prog, mem0)
    with concurrent.futures.ProcessPoolExecutor(8) as ex:
        list(ex.map(job, [(t, n) for t in VARIANTS for n in P.NAMES]))
    for k, name in enumerate(P.NAMES):
        put(os.path.join(GEN, "N_%s.c" % name), native(k, name))
    put(os.path.join(GEN, "T_vcopy.c"), tpl_vcopy(prog["copy"]))
    put(os.path.join(GEN, "T_mmiw.c"), tpl_mmiw(prog["mmi"]))
    put(os.path.join(GEN, "T_tramp.c"), tpl_tramp(prog["call"]))
    headers()
    print("cells:", write_cells())
    o = ["/* generated by tools/gen_transbench.py: arguments, expected results and guest instruction counts */",
         "#define NCLONES %d" % P.NCLONES, "#define NKERN %d" % len(P.KERNELS),
         "typedef struct { const char *name; uint32_t a0, a1, a1step, a2, v0, hash, dyn, stat; } Kern;",
         "static const Kern KERN[NKERN] = {"]
    for name, _fn, args in P.KERNELS:
        v0, h, dyn, stat, _hist = ref[name]
        a, b = args(0), args(1)
        o.append('    {"%s", 0x%x, 0x%x, %d, 0x%x, 0x%08xu, 0x%08xu, %d, %d},'
                 % (name, a[0], a[1], b[1] - a[1], a[2], v0, h, dyn, stat))
        print("%-5s v0 %08x mem %08x dynamic %4d static %3d" % (name, v0, h, dyn, stat))
    o.append("};")
    words = struct.unpack("<%dI" % (0x5000 // 4), bytes(mem0[:0x5000]))
    o.append("#define GUEST_INIT_WORDS %d" % len(words))
    o.append("static const uint32_t guest_init[GUEST_INIT_WORDS] = {")
    o += ["    " + " ".join("0x%xu," % w for w in words[k:k + 12]) for k in range(0, len(words), 12)] + ["};"]
    put(os.path.join(GEN, "expect.h"), "\n".join(o) + "\n")
    put(os.path.join(GEN, "guest_mix.txt"), "".join("%s: %s\n" % (n, ", ".join(
        "%s %d" % kv for kv in sorted(ref[n][4].items(), key=lambda kv: -kv[1]))) for n in P.NAMES))


if __name__ == "__main__":
    main()
