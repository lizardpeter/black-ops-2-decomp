// Pre-analysis: name a MAP-only build from its linker MAP (analysis/<build>/map/publics.tsv, written by
// tools/pdb/extract.py) before auto-analysis, for builds with a MAP and no PDB (the Xbox 360 clients).
//
// Every public with flag "f" becomes a function: disassembled at its address and named, so analysis starts from the
// linker's own entry points (on PowerPC there is no reliable prologue pattern to find them by). Every other public in
// a loaded block becomes a label with its name (data, string literals, vtables). Names are the MAP's decorated ones;
// the Demangler analyzer turns them into namespaces and signatures. Import thunks (__imp_), absolute and
// linker-defined symbols are left to the loader.
//
// Arguments: the publics.tsv path.
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.SymbolTable;

import java.io.BufferedReader;
import java.io.FileReader;

public class ApplyMapNames extends GhidraScript {
	@Override
	public void run() throws Exception {
		String[] args = getScriptArgs();
		if (args.length != 1) {
			printerr("usage: ApplyMapNames.java <publics.tsv>");
			return;
		}
		SymbolTable symbols = currentProgram.getSymbolTable();
		int functions = 0, labels = 0, skipped = 0, failed = 0;
		try (BufferedReader r = new BufferedReader(new FileReader(args[0]))) {
			String line = r.readLine();  // header: va, name, flags, lib, obj
			while ((line = r.readLine()) != null) {
				if (monitor.isCancelled())
					break;
				String[] f = line.split("\t", -1);
				if (f.length < 5)
					continue;
				String name = f[1];
				String obj = f[4];
				if (name.startsWith("__imp_") || obj.equals("<absolute>") || obj.equals("<linker-defined>")) {
					skipped++;
					continue;
				}
				Address a = toAddr(Long.parseLong(f[0], 16));
				MemoryBlock block = currentProgram.getMemory().getBlock(a);
				if (block == null || !block.isInitialized()) {
					skipped++;
					continue;
				}
				try {
					if (f[2].contains("f") && block.isExecute()) {
						if (getInstructionAt(a) == null) {
							DisassembleCommand cmd = new DisassembleCommand(a, null, true);
							cmd.applyTo(currentProgram, monitor);
						}
						Function fn = getFunctionAt(a);
						if (fn == null)
							fn = createFunction(a, name);
						if (fn != null) {
							fn.setName(name, SourceType.IMPORTED);
							functions++;
						} else {
							symbols.createLabel(a, name, SourceType.IMPORTED);
							failed++;
						}
					} else {
						symbols.createLabel(a, name, SourceType.IMPORTED);
						labels++;
					}
				} catch (Exception e) {
					failed++;
				}
			}
		}
		println(String.format("ApplyMapNames: %d functions, %d labels, %d skipped, %d not made functions",
				functions, labels, skipped, failed));
	}
}
