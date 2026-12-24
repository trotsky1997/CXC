# Interpreter-owned packet application

This workspace application consumes the installed SDK's explicit interpreter IO
declarations and two real C translation units. It parses a one-byte length and
payload through an owning memory stream, checks packet length, closes the stream,
and returns the payload sum. The default local packet returns 42 and writes one
line through the bounded output import.

From the CXC workspace root, the normal project entry is:

```text
cx run -p cxc-interpreter-packet --json
```

Its manifest defaults to interpretation. These IO imports are implemented by the
interpreter, so this package does not claim a machine-code application/link route.
The selected CXC must have the real native frontend and adjacent interpreter.

The alternative exact C entry `read_packet` reads four caller-supplied raw bytes:

```text
cx run -p cxc-interpreter-packet --entry read_packet
```

Bytes `03 0a 14 0c` describe the default packet. The input limit is shared with
other interpreter input calls. Program stdin is unavailable with `--json`.

`packet.h` supplies ordinary C declarations. Symbol identity is provided by the
real C frontend and merged LowIR; no generated module aliases or source-text
rewriting are used. Named modules and `import std` are not claimed by this example.
This delivery contains source and test-source registration only, without a run.
