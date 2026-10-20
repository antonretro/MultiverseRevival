// Export function inventory + decompiled pseudocode grouped by namespace (class).
// Args: <outDir> [decompile=true|false]
// Output:
//   <outDir>/functions.tsv   address, name, namespace, size, thunk, library(FID), callers, callees, signature
//   <outDir>/classes.tsv     namespace, function count, vtable symbols
//   <outDir>/decomp/<Namespace>.c   pseudocode, one file per namespace, each function tagged with its address
//@category Recovery
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.util.*;

public class ExportRecovery extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File out = new File(args.length > 0 ? args[0] : "export");
        boolean decompile = args.length < 2 || Boolean.parseBoolean(args[1]);
        out.mkdirs();
        FunctionManager fm = currentProgram.getFunctionManager();

        Map<String, List<Function>> byNs = new TreeMap<>();
        try (PrintWriter w = new PrintWriter(new FileWriter(new File(out, "functions.tsv")))) {
            w.println("address\tname\tnamespace\tsize\tthunk\tlibrary\tcallers\tcallees\tsignature");
            for (Function f : fm.getFunctions(true)) {
                if (monitor.isCancelled()) break;
                String ns = f.getParentNamespace().isGlobal() ? "_global" : f.getParentNamespace().getName(true);
                boolean lib = f.getSymbol().getSource() == SourceType.ANALYSIS ? false : isLibrary(f);
                w.printf("%s\t%s\t%s\t%d\t%b\t%b\t%d\t%d\t%s%n", f.getEntryPoint(), f.getName(), ns,
                    f.getBody().getNumAddresses(), f.isThunk(), lib,
                    f.getCallingFunctions(monitor).size(), f.getCalledFunctions(monitor).size(),
                    f.getSignature().getPrototypeString().replace('\t', ' '));
                if (!f.isThunk() && !f.isExternal()) byNs.computeIfAbsent(ns, k -> new ArrayList<>()).add(f);
            }
        }
        try (PrintWriter w = new PrintWriter(new FileWriter(new File(out, "classes.tsv")))) {
            w.println("namespace\tfunctions\tvtables");
            SymbolTable st = currentProgram.getSymbolTable();
            for (var e : byNs.entrySet()) {
                List<String> vt = new ArrayList<>();
                Namespace n = e.getValue().get(0).getParentNamespace();
                if (!n.isGlobal()) for (Symbol s : st.getSymbols(n))
                    if (s.getName().startsWith("vftable") || s.getName().contains("vbtable")) vt.add(s.getName() + "@" + s.getAddress());
                w.printf("%s\t%d\t%s%n", e.getKey(), e.getValue().size(), String.join(",", vt));
            }
        }
        if (!decompile) return;
        File dd = new File(out, "decomp"); dd.mkdirs();
        DecompInterface di = new DecompInterface();
        di.toggleCCode(true); di.toggleSyntaxTree(false);
        di.openProgram(currentProgram);
        int done = 0, total = byNs.values().stream().mapToInt(List::size).sum(), failed = 0;
        for (var e : byNs.entrySet()) {
            String file = e.getKey().replaceAll("[^A-Za-z0-9_.-]", "_");
            if (file.length() > 120) file = file.substring(0, 100) + "_" + Integer.toHexString(file.hashCode());
            try (PrintWriter w = new PrintWriter(new FileWriter(new File(dd, file + ".c")))) {
                w.println("// Namespace: " + e.getKey());
                w.println("// Ghidra pseudocode, auto-generated. NOT original source. Addresses are Mario.exe VAs.");
                for (Function f : e.getValue()) {
                    if (monitor.isCancelled()) return;
                    DecompileResults r = di.decompileFunction(f, 60, monitor);
                    w.println();
                    w.println("// @" + f.getEntryPoint() + "  size=" + f.getBody().getNumAddresses());
                    if (r != null && r.decompileCompleted()) w.print(r.getDecompiledFunction().getC());
                    else { failed++; w.println("// DECOMPILE FAILED: " + (r == null ? "null" : r.getErrorMessage())); }
                    if (++done % 500 == 0) println("decompiled " + done + "/" + total);
                }
            }
        }
        di.dispose();
        println("done: " + done + " functions, failed " + failed);
    }

    private boolean isLibrary(Function f) {
        // Function ID / signature matches are recorded as IMPORTED/USER_DEFINED symbols with a "Library Function" bookmark.
        var bm = currentProgram.getBookmarkManager().getBookmarks(f.getEntryPoint());
        for (var b : bm) if (b.getCategory().contains("Library") || b.getComment().contains("Function ID")) return true;
        return false;
    }
}
