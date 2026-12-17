const assert = require("node:assert/strict");
const { execFileSync } = require("node:child_process");
const { cases } = require("./forecast.json");
assert.equal(cases.length, 216);
const output = execFileSync(process.argv[2], [], {
  input: cases.map(c => c.input).join("\n") + "\n", encoding: "utf8",
}).trim().split("\n");
assert.equal(output.length, cases.length);
cases.forEach(({ input, expected }, i) => {
  assert.deepEqual(output[i].trim().split(" ").map(Number), expected, input);
});
console.log(cases.length, "forecast and chart scenarios passed");
