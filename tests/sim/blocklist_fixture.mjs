#!/usr/bin/env node
// The simulator's list of known bad files (KEROSENE_SIM_BLOCKLIST), on top of the Workshop's fixture:
//   node tests/sim/workshop_fixture.mjs <dir> && node tests/sim/blocklist_fixture.mjs <dir>
// adds blocklist.json and .sig, signed with the fixture's own key, to copies of its first catalog:
//   bl1       list 100: "bad one" is malware, "bad two" is blocked
//   bl2       list 200: only "bad one", and Hello Addon's .asi
//   bl3       list 300: Hello Addon 1.0.0 isn't on it, so it can be installed
//   bl4       list 400: as bl2
//   blforged  list 900 with one byte changed
//   blcat     the Workshop's catalog and its good signature, served as the list
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
const dir = path.resolve(process.argv[2]);
const key = crypto.createPrivateKey(fs.readFileSync(path.join(dir, 'key.pem')));
const web = (n) => path.join(dir, n, 'kerosene.gg', 'workshop', 'v1');
const sha = (s) => crypto.createHash('sha256').update(s).digest('hex');
const bad = (text, kind, reason) => ({ sha256: sha(text), size: Buffer.byteLength(text), kind, name: 'Example.asi', reason });
const catalog = JSON.parse(fs.readFileSync(path.join(web('web1'), 'index.json'), 'utf8'));
const hello = catalog.items.find((i) => i.id === 'test.hello-addon').files.find((f) => f.path.endsWith('.asi'));
const one = bad('bad one', 'malware', 'Steals ~r~sign-ins.'), two = bad('bad two', 'blocked', 'Taken down by its author.');
function put(name, sequence, files, change) {
  fs.cpSync(path.join(dir, 'web1'), path.join(dir, name), { recursive: true });
  const text = Buffer.from(JSON.stringify({ kerosene_blocklist: 1, sequence, generated: sequence, files }));
  const sig = crypto.sign(null, text, key).toString('hex');
  if (change) text[text.length - 5] ^= 1;
  fs.writeFileSync(path.join(web(name), 'blocklist.json'), text);
  fs.writeFileSync(path.join(web(name), 'blocklist.json.sig'), sig + '\n');
}
put('bl1', 100, [one, two]);
put('bl2', 200, [one, { sha256: hello.sha256, size: hello.size, kind: 'malware', name: 'Hello.asi', reason: 'A test.' }]);
put('bl3', 300, [one]);
put('bl4', 400, [one, { sha256: hello.sha256, size: hello.size, kind: 'malware', name: 'Hello.asi', reason: 'A test.' }]);
put('blforged', 900, [], true);
put('blcat', 901, []);
fs.copyFileSync(path.join(web('blcat'), 'index.json'), path.join(web('blcat'), 'blocklist.json'));
fs.copyFileSync(path.join(web('blcat'), 'index.json.sig'), path.join(web('blcat'), 'blocklist.json.sig'));
