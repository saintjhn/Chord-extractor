const fs = require("node:fs");
const assert = require("node:assert/strict");
const vm = require("node:vm");
const html = fs.readFileSync("Tools/MIDI.html", "utf8");
const source = html.split("<script>")[1].split("const file = document")[0];
const convert = vm.runInNewContext(source + "\nconvert");
for (const name of ["single", "range", "high", "fast"]) {
  const input = fs.readFileSync("build/" + name + ".mid");
  const result = convert(input);
  assert.ok(result.notes > 0);
  assert.equal(result.tracks, name === "single" ? 1 : 3);
  const again = convert(result.output);
  assert.equal(again.tracks, 1);
  assert.equal(again.notes, result.notes);
  assert.deepEqual(Buffer.from(again.output), Buffer.from(result.output));
  if (name === "single") assert.deepEqual(Buffer.from(result.output), input);
  assert.throws(() => convert(input.subarray(0, -1)));
}
const blank = Uint8Array.from([77,84,104,100,0,0,0,6,0,0,0,1,1,224,77,84,114,107,0,0,0,4,0,255,47,0]);
assert.throws(() => convert(blank), /0 notas/);
