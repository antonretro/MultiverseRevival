// Walk every RTTI vftable symbol, list each slot whose target is not a defined function,
// create those functions (plus undefined call targets they reach), and decompile them.
// Run read-only (-readOnly) so the shared project is never modified.
// Args: <outDir>
// Output (outDir):
//   vtable_slots.tsv        class, vtable, slot, target, status (ok | missing | mid_function | created | create_failed)
//   functions_missing.tsv   same columns as functions.tsv, for every function this script created
//   decomp/_missing_vtables.c   pseudocode, "// @addr  size=N" blocks like ExportRecovery
//@category Recovery
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.util.*;

public class ExportMissingVtables extends GhidraScript {
    private Memory mem;
    private FunctionManager fm;

    private Address ptrAt(Address a) {
        try {
            long v = mem.getInt(a) & 0xffffffffL;
            return toAddr(v);
        } catch (Exception e) { return null; }
    }

    private boolean isCode(Address t) {
        if (t == null) return false;
        MemoryBlock b = mem.getBlock(t);
        return b != null && b.isExecute() && b.isInitialized();
    }

    private Function makeFunction(Address t) {
        Function f = fm.getFunctionAt(t);
        if (f != null) return f;
        if (getInstructionAt(t) == null) {
            DisassembleCommand dc = new DisassembleCommand(t, null, true);
            dc.applyTo(currentProgram, monitor);
        }
        CreateFunctionCmd cc = new CreateFunctionCmd(t);
        cc.applyTo(currentProgram, monitor);
        return fm.getFunctionAt(t);
    }

    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args.length > 0 ? args[0] : "export_missing");
        new File(out, "decomp").mkdirs();
        mem = currentProgram.getMemory();
        fm = currentProgram.getFunctionManager();
        SymbolTable st = currentProgram.getSymbolTable();
        Listing listing = currentProgram.getListing();

        // 1. collect vtables
        List<Symbol> vts = new ArrayList<>();
        for (Symbol s : st.getAllSymbols(true))
            if (s.getName().equals("vftable") && s.getSymbolType() == SymbolType.LABEL) vts.add(s);
        vts.sort(Comparator.comparing(Symbol::getAddress));
        Set<Address> vtAddrs = new HashSet<>();
        for (Symbol s : vts) vtAddrs.add(s.getAddress());
        println("vftables: " + vts.size());

        // 2. walk slots
        List<String[]> rows = new ArrayList<>();
        LinkedHashSet<Address> missing = new LinkedHashSet<>();
        Map<Address, String> owner = new HashMap<>();
        for (Symbol s : vts) {
            String cls = s.getParentNamespace().getName(true);
            Address a = s.getAddress();
            for (int i = 0; i < 1024; i++) {
                Address sa = a.add(4L * i);
                if (i > 0) {
                    if (vtAddrs.contains(sa)) break;
                    Symbol p = st.getPrimarySymbol(sa);
                    if (p != null && p.getSource() != SourceType.DEFAULT && !p.getName().startsWith("PTR_")) break;
                    if (p != null && p.getName().startsWith("vftable_meta_ptr")) break;
                }
                Address t = ptrAt(sa);
                if (!isCode(t)) break;
                // Walked past the table into UTF-16 text (e.g. 0x006f0064 = L"do"): stop.
                long v = t.getOffset();
                if ((v & 0xff00ff00L) == 0 && (v & 0xff) >= 0x20 && (v & 0xff) < 0x7f
                        && ((v >> 16) & 0xff) >= 0x20 && ((v >> 16) & 0xff) < 0x7f) break;
                String status;
                Function f = fm.getFunctionAt(t);
                if (f != null) status = "ok";
                else if (fm.getFunctionContaining(t) != null) status = "mid_function";
                else { status = "missing"; missing.add(t); owner.putIfAbsent(t, cls + "::vf" + i); }
                rows.add(new String[]{cls, a.toString(), Integer.toString(i), t.toString(), status});
            }
        }
        println("slots: " + rows.size() + ", missing targets: " + missing.size());

        // 3. create functions, then chase undefined call targets
        LinkedHashSet<Address> created = new LinkedHashSet<>();
        Set<Address> failed = new HashSet<>();
        Deque<Address> work = new ArrayDeque<>(missing);
        int guard = 0;
        while (!work.isEmpty() && guard++ < 20000) {
            if (monitor.isCancelled()) break;
            Address t = work.poll();
            if (created.contains(t) || failed.contains(t)) continue;
            if (fm.getFunctionAt(t) != null && !missing.contains(t)) continue;
            Function f = makeFunction(t);
            if (f == null) { failed.add(t); continue; }
            created.add(t);
            for (Instruction ins : listing.getInstructions(f.getBody(), true)) {
                if (!ins.getFlowType().isCall()) continue;
                for (Address d : ins.getFlows()) {
                    if (isCode(d) && fm.getFunctionAt(d) == null && fm.getFunctionContaining(d) == null) {
                        work.add(d);
                        owner.putIfAbsent(d, "callee_of_" + t);
                    }
                }
            }
        }
        println("created: " + created.size() + ", failed: " + failed.size());

        try (PrintWriter w = new PrintWriter(new FileWriter(new File(out, "vtable_slots.tsv")))) {
            w.println("class\tvtable\tslot\ttarget\tstatus");
            for (String[] r : rows) {
                Address t = toAddr(r[3]);
                String status = r[4];
                if (status.equals("missing")) status = created.contains(t) ? "created" : "create_failed";
                w.println(String.join("\t", r[0], r[1], r[2], r[3], status));
            }
        }

        DecompInterface di = new DecompInterface();
        di.toggleCCode(true); di.toggleSyntaxTree(false);
        di.openProgram(currentProgram);
        int bad = 0;
        try (PrintWriter tw = new PrintWriter(new FileWriter(new File(out, "functions_missing.tsv")));
             PrintWriter w = new PrintWriter(new FileWriter(new File(out, "decomp/_missing_vtables.c")))) {
            tw.println("address\tname\tnamespace\tsize\tthunk\tlibrary\tcallers\tcallees\tsignature\torigin");
            w.println("// Namespace: _missing_vtables (functions not defined in the original export; created by ExportMissingVtables.java)");
            w.println("// Ghidra pseudocode, auto-generated. NOT original source. Addresses are Mario.exe VAs.");
            List<Address> sorted = new ArrayList<>(created);
            Collections.sort(sorted);
            for (Address t : sorted) {
                Function f = fm.getFunctionAt(t);
                if (f == null) continue;
                tw.printf("%s\t%s\t%s\t%d\t%b\t%b\t%d\t%d\t%s\t%s%n", f.getEntryPoint(), f.getName(), "_missing",
                    f.getBody().getNumAddresses(), f.isThunk(), false,
                    f.getCallingFunctions(monitor).size(), f.getCalledFunctions(monitor).size(),
                    f.getSignature().getPrototypeString().replace('\t', ' '), owner.getOrDefault(t, ""));
                DecompileResults r = di.decompileFunction(f, 60, monitor);
                w.println();
                w.println("// @" + f.getEntryPoint() + "  size=" + f.getBody().getNumAddresses() + "  origin=" + owner.getOrDefault(t, ""));
                if (r != null && r.decompileCompleted()) w.print(r.getDecompiledFunction().getC());
                else { bad++; w.println("// DECOMPILE FAILED: " + (r == null ? "null" : r.getErrorMessage())); }
            }
        }
        di.dispose();
        println("done: decompiled " + created.size() + ", failed " + bad);
    }
}
