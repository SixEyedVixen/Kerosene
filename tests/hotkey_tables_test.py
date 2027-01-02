#!/usr/bin/env python3
"""The automatic hotkeys of each launcher (src/ui.cpp, kAuto*) against that launcher's own keys (reservedKey's tables).

    python tests/hotkey_tables_test.py

A table has one entry per ui::Hotkey, no key twice, and none the launcher keeps for itself: such a hotkey would get a
spare key instead, and not the one the docs name. Newer launchers' tables also stay off Spooner Mode's own keys (#625).
"""
import os, re, sys

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src')
ui = open(os.path.join(SRC, 'ui.cpp'), encoding='utf-8').read()
core = open(os.path.join(SRC, 'core.h'), encoding='utf-8').read()

# The launcher's own keys are in the table of this name.
OWN = {'kAutoDarner': 'kDarner', 'kAutoLarp': 'kLarp', 'kAutoTequila': 'kTequila', 'kAutoCoroq': 'kCoroq', 'kAutoLucia': 'kLucia',
       'kAutoSuspectNative': 'kNative', 'kAutoSuspect': 'kClassic', 'kAutoLeila': 'kLeila', 'kAutoEngineHook': 'kEngineHook'}
OFF_SPOONER = ('kAutoTequila', 'kAutoCoroq', 'kAutoSuspectNative', 'kAutoSuspect', 'kAutoLeila', 'kAutoMandy', 'kAutoEngineHook', 'kAutoCnf')
ENGINEHOOK = ['VK_F4', 'VK_SCROLL', 'VK_F2', 'VK_HOME', 'VK_END', 'VK_PAUSE']  # as the docs and the installers say

fails = 0
def check(ok, what):
    global fails
    if not ok:
        fails += 1
        print('FAIL ' + what)

autos = {n: [k.strip() for k in body.split(',')] for n, body in re.findall(r'^const int (kAuto\w+)\[\] = \{([^}]*)\};', ui, re.M)}
owns = {n: re.findall(r'\{(VK_\w+), "', body) for n, body in re.findall(r'(?:static )?const (?:Taken|struct \{[^}]*\}) (k\w+)\[\] = \{(.*?)\};', ui, re.S)}
sizes = {len(v) for v in autos.values()}
check(len(autos) >= 15 and len(sizes) == 1, 'every table has the same number of hotkeys: %s' % sizes)
for name, keys in autos.items():
    used = [k for k in keys if k != '0']
    check(len(used) == len(set(used)), name + ' has a key twice')
    check('std::size(%s)' % name in ui, name + ' is in the size checks')
    check(len(re.findall(r'\b%s\b' % name, ui)) >= 3, name + ' is used')
for name, own in OWN.items():
    check(bool(owns.get(own)), own + ' was found')
    clash = set(autos[name]) & set(owns.get(own, ()))
    check(not clash, '%s uses a key of %s: %s' % (name, own, sorted(clash)))
for name in OFF_SPOONER:
    check(not {'VK_PRIOR', 'VK_NEXT', 'VK_DELETE'} & set(autos[name]), name + " uses one of Spooner Mode's own keys")
check([k for k in autos['kAutoEngineHook'] if k != '0'][:6] == ENGINEHOOK, 'EngineHook has the keys its docs name')
check(set(owns['kEngineHook']) == {'VK_F%d' % n for n in range(6, 13)} | {'VK_OEM_4', 'VK_OEM_6'}, "EngineHook's own keys")
CNF = ['VK_F7', 'VK_F8', 'VK_F9', 'VK_HOME', 'VK_F5', 'VK_F6']
check([k for k in autos['kAutoCnf'] if k != '0'][:6] == CNF, 'CNF 2.0 has the keys its docs name')
check(not {'VK_F10', 'VK_F11'} & set(autos['kAutoCnf']), "CNF 2.0's own keys, F10 and F11, stay free")
check(re.search(r"layer\(\) == Layer::Cnf && \(vk == VK_F10 \|\| vk == VK_F11\)", ui), "CNF 2.0's own keys can't be picked")
layers = re.search(r'enum class Layer : uint8_t \{([^}]*)\}', core).group(1).replace(' ', '').split(',')
for layer in layers[1:]:  # VIctory is the default of each switch
    check(len(re.findall(r'case Layer::%s:' % layer, ui)) >= 2, layer + ' has a name and keys')
print('FAILED: %d' % fails if fails else 'ok: %d hotkey tables, %d launchers' % (len(autos), len(layers)))
sys.exit(1 if fails else 0)
