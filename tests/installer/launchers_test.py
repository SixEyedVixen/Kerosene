# Tests for release/install.bat and update.bat with the launchers added in 0.15.0: Coroq, DarlingLucia, Nerr 7, VIctory
# Bogdy, Vodka's forks, darner's folders and bandaid's own zip; the ones after that (Suspect, Leila... EngineHook, CNF 2.0) too.
# Fake launcher folders under %TEMP%, with LOCALAPPDATA, APPDATA and the user folder pointed there: nothing real is touched.
#   python tests/installer/launchers_test.py [part of a test's name]
# run-tests.cmd has the tests for every other launcher and for update.bat.
import os,sys,json,re as _re,shutil,subprocess,tempfile,concurrent.futures as cf
K=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); B=os.path.join(os.path.realpath(tempfile.gettempdir()),'kerosene-launchers-test-%d'%os.getpid()); os.makedirs(B)
def w(p,b=b'x'): os.makedirs(os.path.dirname(p),exist_ok=True); open(p,'wb').write(b if isinstance(b,bytes) else b.encode())
def zipd(d,larp):
    for f in ('install.bat','update.bat'): os.makedirs(d,exist_ok=True); shutil.copy(K+'\\release\\'+f,d)
    w(d+r'\mods\Kerosene.asi',b'NEW KEROSENE-VERSION:0.15.0-alpha: [Kerosene] Despawn Previous'); w(d+r'\mods\ViceHook.dll',b'NEWVH'); w(d+r'\mods\Kerosene\banner.png')
    if larp: w(d+r'\bin\xinput1_4.dll',b'LOADER')
def env(r,**k):
    e={k_:v for k_,v in os.environ.items() if not k_.upper().startswith(('DARNER','COROQ','SUSPECT','VICTORY','ENGINEHOOK'))}
    for n in ('la','ra','home','tmp'): os.makedirs(r+'\\'+n,exist_ok=True)
    e.update(LOCALAPPDATA=r+r'\la',APPDATA=r+r'\ra',USERPROFILE=r+r'\home',TEMP=r+r'\tmp',TMP=r+r'\tmp',ONEDRIVE='',KEROSENE_LARP_SEARCH=r+r'\home',KEROSENE_TEST_CLOSED='1',KEROSENE_TEST_OTHER_PADS='0',PATH=r'C:\Windows\System32;C:\Windows;C:\Windows\System32\WindowsPowerShell\v1.0'); e.pop('NoDefaultCurrentDirectoryInExePath',None); e.update(k); return e
# Each run has a console of its own: the one this was started from may be on another code page (the release script's is on
# UTF-8), which changes what install.bat can pass on. cp: the code page to run it with.
def run(r,z,*a,inp=None,cp=None,**k):
    c='"'+('chcp %d >nul & '%cp if cp else '')+'"'+z+'\\install.bat" '+' '.join('"%s"'%x if ' ' in x or '\\' in x else x for x in a)+' /nopause"'
    p=subprocess.run('cmd /d /c '+c,env=env(r,**k),input=(inp or '').encode(),capture_output=True,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW); return p.returncode,p.stdout.decode('mbcs')
COROQ={'schema_version':2,'data':'C:\\Users\\ZoÃ« & <co>\\x','added':1,'library':[{'path':'C:\\g\\game.exe','added':639337702944930666,'ownMods':False,'scale':0.1,'mods':None,'scriptHooks':None,'scriptHooksOff':None}],'mods':[],'scriptHooks':[],'scriptHooksOff':[],'saveCopy':None}
def cset(r,j): w(r+r'\ra\Coroq\settings',j if isinstance(j,(str,bytes)) else json.dumps(j,ensure_ascii=False,separators=(',',':')))
def cget(r): return json.loads(open(r+r'\ra\Coroq\settings','rb').read().decode('utf-8'))
LU={'allowNativeMods':False,'appearance':{'blurPx':14},'cacheDir':'','dataDir':'','revision':639337702944930666,'zz':'Ã©'}
def lucia(d,portable=True,**k):
    w(d+r'\DarlingLucia Launcher.exe'); w(d+r'\bin\DarlingLucia.exe'); w(d+r'\bin\victory.exe')
    if portable: w(d+r'\portable.txt'); w(d+r'\Data\launcher-settings.json',json.dumps(dict(LU,**k),ensure_ascii=False,indent=2))
T=[]
def test(f): T.append(f); return f
def base(n,larp): r=os.path.join(B,n); z=r+r'\zip'; zipd(z,larp); return r,z
def has(p): return os.path.exists(p)
@test
def coroq_basic():
    out=[]
    for larp in (0,1):
        r,z=base('cb%d'%larp,larp); cset(r,COROQ); rc,o=run(r,z,'coroq','/y'); H=r+r'\la\Coroq\kerosene'; j=cget(r); hook=H+r'\ViceHook.dll'
        out+=[('rc0',rc==0),('files',all(os.path.exists(H+'\\'+f) for f in ('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png',r'Kerosene\version.txt'))),('hook on',j['scriptHooks']==[hook]),('rest same',{**j,'scriptHooks':[]}==COROQ),('bignum',b'639337702944930666' in open(r+r'\ra\Coroq\settings','rb').read()),('noBOM',open(r+r'\ra\Coroq\settings','rb').read()[:1]==b'{'),('backup',any('coroq-settings.json' in f for _,_,f in os.walk(r+r'\la\Coroq\Kerosene-backup'))),('F7 said','menu with F7' in o)]
        rc,o=run(r,z,'coroq','/y'); out+=[('2nd run on already',rc==0 and 'Kerosene is on in Coroq' in o and cget(r)==j)]
        rc,o=run(r,z,'/list'); out+=[('listed','KEROSENE-INSTALL|Coroq|any|coroq|'+H+'|' in o)]
    return out
@test
def coroq_own():
    r,z=base('co',1); j=json.loads(json.dumps(COROQ)); j['scriptHooks']=['D:\\other.dll','C:\\old\\kerosene\\ViceHookCoroq.dll']; j['scriptHooksOff']=['C:\\old\\kerosene\\vicehookcoroq.dll']; j['library'][0].update(ownMods=True,scriptHooks=['E:\\x.dll'],scriptHooksOff=[]); j['library'].append({'path':'q','ownMods':False}); cset(r,j); rc,o=run(r,z,'coroq','/y'); g=cget(r); hook=r+r'\la\Coroq\kerosene\ViceHook.dll'
    return [('rc',rc==0),('old replaced',g['scriptHooks']==['D:\\other.dll',hook]),('off cleared',g['scriptHooksOff']==[]),('ownMods too',g['library'][0]['scriptHooks']==['E:\\x.dll',hook]),('other game untouched',g['library'][1]=={'path':'q','ownMods':False})]
@test
def coroq_bad():
    out=[]
    r,z=base('cm',0); rc,o=run(r,z,'coroq','/y'); out+=[('no settings: one more step',rc==0 and 'ONE MORE STEP: start Coroq once' in o and not os.path.exists(r+r'\ra\Coroq\settings'))]
    for n,b in (('ce',''),('cx','{"schema_version":2,'),('cv','{"scriptHooks":[]}')):
        r,z=base(n,0); cset(r,b); rc,o=run(r,z,'coroq','/y'); out+=[(n+' left alone',open(r+r'\ra\Coroq\settings','rb').read()==b.encode() and "wasn't changed" in o and 'ONE MORE STEP' in o)]
    r,z=base('cf',0); j=dict(COROQ,scriptHooks=['C:\\%d.dll'%i for i in range(16)]); cset(r,j); rc,o=run(r,z,'coroq','/y'); out+=[('16 full',cget(r)==j and 'all 16 are used' in o)]
    return out
@test
def coroq_hook():
    out=[]
    # the starter of an earlier try beside it: put aside, and out of the list
    r,z=base('ch1',1); H=r+r'\la\Coroq\kerosene'; w(H+r'\ViceHookCoroq.dll'); cset(r,dict(COROQ,scriptHooks=[H+r'\ViceHookCoroq.dll'])); rc,o=run(r,z,'coroq','/y'); out+=[('older starter gone',rc==0 and cget(r)['scriptHooks']==[H+r'\ViceHook.dll'] and not has(H+r'\ViceHookCoroq.dll') or print(o))]
    # a ViceHook.dll of the player's own in the list: Kerosene goes beside it, and the list stays as it is
    for n in ('ch2','ch2 ^&(x)!'):
        r,z=base(n,0); d=r+r'\home\my mods'; w(d+r'\ViceHook.dll',b'x'); w(d+r'\other.asi'); q=dict(COROQ,scriptHooks=['E:\\a.dll',d+r'\ViceHook.dll']); cset(r,q); rc,o=run(r,z,'coroq','/y'); out+=[(n+' beside their ViceHook',rc==0 and has(d+r'\Kerosene.asi') and has(d+r'\other.asi') and not has(r+r'\la\Coroq\kerosene') and cget(r)==q or print(o))]
        rc,o=run(r,z,'/list'); out+=[(n+' listed there','KEROSENE-INSTALL|Coroq|any|coroq|'+d+'|' in o or print(o))]
    # one that isn't there any more doesn't count
    r,z=base('ch3',0); cset(r,dict(COROQ,scriptHooks=['E:\\gone\\ViceHook.dll'])); rc,o=run(r,z,'coroq','/y'); H=r+r'\la\Coroq\kerosene'; out+=[('a missing one is passed over',rc==0 and cget(r)['scriptHooks']==['E:\\gone\\ViceHook.dll',H+r'\ViceHook.dll'] or print(o))]
    # a game's own list that starts another ViceHook: said, and nothing written
    r,z=base('ch4',0); d=r+r'\home\own'; w(d+r'\ViceHook.dll'); q=json.loads(json.dumps(COROQ)); q['library'][0].update(ownMods=True,scriptHooks=[d+r'\ViceHook.dll']); cset(r,q); rc,o=run(r,z,'coroq','/y'); out+=[('own list with another ViceHook',cget(r)==q and 'only one can run' in o and 'ONE MORE STEP' in o or print(o))]
    # switched off by the player before: on again, once
    r,z=base('ch5',0); H=r+r'\la\Coroq\kerosene'; cset(r,dict(COROQ,scriptHooksOff=[H+r'\ViceHook.dll'])); rc,o=run(r,z,'coroq','/y'); g=cget(r); out+=[('on again',g['scriptHooks']==[H+r'\ViceHook.dll'] and g['scriptHooksOff']==[])]
    return out
@test
def coroq_profile():
    r,z=base('cp ^&(x)',0); pd=r+r'\prof'; w(pd+r'\Roaming\Coroq\settings',json.dumps(COROQ)); rc,o=run(r,z,'coroq','/y',COROQ_PROFILE_DIR=pd); j=json.load(open(pd+r'\Roaming\Coroq\settings',encoding='utf-8')); return [('profile dir, ^&() in path',rc==0 and j['scriptHooks']==[pd+r'\Local\Coroq\kerosene\ViceHook.dll'])]
@test
def lucia_basic():
    out=[]
    for n,larp,arg in (('lb0',0,''),('lb1',1,''),('lx^&(q)',1,r'\bin\victory.exe'),('lf',0,r'\DarlingLucia Launcher.exe'),('ld',1,r'\Data\Mods')):
        r,z=base(n,larp); d=r+r'\home\Games\DL 2'; lucia(d)
        if arg.endswith('Mods'): os.makedirs(d+arg)
        old=open(d+r'\Data\launcher-settings.json','rb').read(); rc,o=run(r,z,d+arg,'/y'); new=open(d+r'\Data\launcher-settings.json','rb').read()
        out+=[(n+' files',rc==0 and all(os.path.exists(d+'\\Data\\Mods\\'+f) for f in ('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png'))),(n+' only the switch',new==old.replace(b'"allowNativeMods": false',b'"allowNativeMods": true')),(n+' not VIctory',not os.path.exists(r+r'\la\victory')),(n+' F9','menu with F9' in o)]
        rc,o=run(r,z,'/list'); out+=[(n+' listed','KEROSENE-INSTALL|DarlingLucia|any|'+d+'|'+d+r'\Data\Mods|' in o)]
        rc,o=run(r,z,'/which',d+arg); out+=[(n+' which','DarlingLucia|any|'+d+'|' in o)]
    return out
@test
def lucia_more():
    out=[]
    r,z=base('li',0); d=r+r'\home\prog'; lucia(d,False); L=r+r'\la\DarlingLucia'; w(L+r'\launcher-settings.json',json.dumps(LU)); rc,o=run(r,z,d,'/y'); out+=[('installed copy',rc==0 and os.path.exists(L+r'\Mods\Kerosene.asi') and json.load(open(L+r'\launcher-settings.json'))['allowNativeMods'] is True)]
    r,z=base('la1',0); w(r+r'\la\DarlingLucia\launcher-settings.json',json.dumps(LU)); rc,o=run(r,z,'/y'); out+=[('installed found by itself',rc==0 and os.path.exists(r+r'\la\DarlingLucia\Mods\Kerosene.asi'))]
    r,z=base('lr',1); d=r+r'\home\DL'; lucia(d,dataDir='.\\Elsewhere'); rc,o=run(r,z,d,'/y'); out+=[('relative dataDir',os.path.exists(d+r'\Elsewhere\Mods\Kerosene.asi') and not os.path.exists(d+r'\Data\Mods'))]
    r,z=base('la2',1); d=r+r'\home\DL'; lucia(d,dataDir=r+r'\far'); rc,o=run(r,z,d,'/y'); out+=[('absolute dataDir',os.path.exists(r+r'\far\Mods\Kerosene.asi'))]
    r,z=base('lp',0); d=r+r'\home\DL'; lucia(d); w(d+r'\Data\launcher-settings.pending'); rc,o=run(r,z,d,'/y'); out+=[('pending: left alone',json.load(open(d+r'\Data\launcher-settings.json',encoding='utf-8'))['allowNativeMods'] is False and 'ONE MORE STEP' in o)]
    r,z=base('ln',0); d=r+r'\home\DL'; lucia(d); os.remove(d+r'\Data\launcher-settings.json'); rc,o=run(r,z,d,'/y'); out+=[('no settings yet',rc==0 and 'ONE MORE STEP' in o and os.path.exists(d+r'\Data\Mods\Kerosene.asi'))]
    r,z=base('lo',0); d=r+r'\home\DL'; lucia(d); w(d+r'\Data\Mods\Kerosene.asi.disabled'); rc,o=run(r,z,d,'/y'); out+=[('.disabled moved',not os.path.exists(d+r'\Data\Mods\Kerosene.asi.disabled') and 'switched-off copy' in o)]
    return out
@test
def finds():
    out=[]
    r,z=base('f1',0); d=r+r'\home\Desktop\launchers\DL'; lucia(d); rc,o=run(r,z,inp='1Y'); out+=[('vd: portable found on the desktop',os.path.exists(d+r'\Data\Mods\Kerosene.asi'))]
    r,z=base('f2',0); d=r+r'\home\Desktop\DL'; lucia(d); cset(r,COROQ); os.makedirs(r+r'\la\victory'); os.makedirs(r+r'\la\darner'); rc,o=run(r,z,inp='1A'); out+=[('vd: all four',all(os.path.exists(x) for x in (d+r'\Data\Mods\Kerosene.asi',r+r'\la\Coroq\kerosene\Kerosene.asi',r+r'\la\victory\mods\Kerosene.asi',r+r'\la\darner\mods\Kerosene.asi')) or print(o))]
    r,z=base('f3',0); cset(r,COROQ); os.makedirs(r+r'\la\victory'); rc,o=run(r,z,'/y'); out+=[('vd /y: VIctory as before',os.path.exists(r+r'\la\victory\mods\Kerosene.asi') and not os.path.exists(r+r'\la\Coroq\kerosene'))]
    r,z=base('f4',1); cset(r,COROQ); d=r+r'\home\DL'; lucia(d); rc,o=run(r,z,inp='1A'); out+=[('larp: both',os.path.exists(r+r'\la\Coroq\kerosene\Kerosene.asi') and os.path.exists(d+r'\Data\Mods\Kerosene.asi') or print(o))]
    r,z=base('f5',0); cset(r,COROQ); d=r+r'\home\far\DL'; lucia(d); rc,o=run(r,z,inp='1N'+d+'\r\n'); out+=[('vd: N asks for a folder','File or folder' in o or 'Drag the file' in o)]
    return out
def nerr7(d,played=True,opt='console_model = series-x\r\nrain_fix = on\r\n'):
    w(d+r'\Nerr.exe'); w(d+r'\runtime\bin\hustler_game.dll'); w(d+r'\runtime\bin\hustler.exe')
    if played: w(d+r'\runtime\bin\larp.exe')
    if opt is not None: w(d+r'\runtime\options.ini',opt)
@test
def nerr():
    out=[]
    for n,arg,pl in (('n0','',True),('n1','',False),('n^&2',r'\Nerr.exe',False),('n3',r'\runtime',True),('n4',r'\runtime\bin',False)):
        r,z=base(n,1); d=r+r'\home\Nerr-7.0'; nerr7(d,pl); rc,o=run(r,z,d+arg,'/y'); R=d+r'\runtime'
        out+=[(n+' files',rc==0 and all(os.path.exists(R+'\\kerosene\\'+f) for f in ('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png'))),(n+' no loader, no mods',not os.path.exists(R+r'\bin\xinput1_4.dll') and not os.path.exists(R+r'\mods')),(n+' trainer',open(R+r'\options.ini','rb').read()==b'console_model = series-x\r\nrain_fix = on\r\ntrainer = kerosene\r\n'),(n+' F11','menu with F11' in o)]
        rc,o=run(r,z,'/list'); out+=[(n+' list','KEROSENE-INSTALL|Nerr 7|larp|'+R+'|'+R+r'\kerosene|' in o)]
        rc,o=run(r,z,'/which',d+(arg if not arg.endswith('exe') else '')); out+=[(n+' which','|Nerr 7|larp|'+R+'|'+R+r'\kerosene|' in o)]
        rc,o=run(r,z,'/which',R+r'\kerosene'); out+=[(n+' which kerosene','|Nerr 7|larp|'+R+'|' in o)]
        rc,o=run(r,z,d,'/y'); out+=[(n+' again',rc==0 and 'Kerosene is on in Nerr' in o)]
    for i,(a,b) in enumerate((('trainer = off\r\nx = 1\r\n','trainer = kerosene\r\nx = 1\r\n'),('x = 1\r\n  trainer=menyoo  \r\n','x = 1\r\n  trainer=kerosene  \r\n'),('x = 1','x = 1\r\ntrainer = kerosene\r\n'),(None,'trainer = kerosene\r\n'),('a = b\nq = c\n','a = b\nq = c\ntrainer = kerosene\n'),('trainer = off\r\ntrainer = menyoo\r\n','trainer = kerosene\r\ntrainer = kerosene\r\n'))):
        r,z=base('no%d'%i,1); d=r+r'\home\N'; nerr7(d,opt=a); rc,o=run(r,z,d,'/y'); g=open(d+r'\runtime\options.ini','rb').read().decode(); out+=[('options %d %r'%(i,g),g==b)]
    r,z=base('nu',1); d=r+r'\home\N'; nerr7(d); R=d+r'\runtime'; w(d+r'\Nerr Launcher.exe'); w(R+r'\mods\Kerosene.asi','old'); w(R+r'\mods\ViceHook.dll','old'); w(R+r'\mods\Kerosene\settings.ini','mine'); w(R+r'\mods\other.asi','o'); w(R+r'\mods\ViceHook.ini','vh'); w(R+r'\bin\xinput1_4.dll','LOADER'); rc,o=run(r,z,d,'/y')
    out+=[('upgraded: old out',rc==0 and not any(os.path.exists(R+x) for x in (r'\mods\Kerosene.asi',r'\mods\ViceHook.dll',r'\bin\xinput1_4.dll'))),('its data folder stays',has(R+r'\mods\Kerosene\settings.ini')),('settings carried',open(R+r'\kerosene\Kerosene\settings.ini').read()=='mine'),('other mod left',os.path.exists(R+r'\mods\other.asi') and 'other mods are still' in o),('said',"Your settings from" in o),('ViceHook.ini carried',open(R+r'\kerosene\ViceHook.ini').read()=='vh')]
    r,z=base('nh',1); d=r+r'\home\Hustler'; w(d+r'\bin\hustler_game.dll'); w(d+r'\bin\hustler.exe'); w(r+r'\home\H2\runtime\bin\hustler_game.dll'); a=run(r,z,d,'/y'); b=run(r,z,'/y'); out+=[('another Hustler build is not Nerr 7',a[0]==1 and b[0]==1 and not has(d+r'\kerosene') and not has(r+r'\home\H2\runtime\kerosene'))]
    r,z=base('nm',1); d=r+r'\home\N'; nerr7(d); w(d+r'\runtime\bin\xinput1_4.dll','VISE'); rc,o=run(r,z,d,'/y'); out+=[('foreign loader kept',open(d+r'\runtime\bin\xinput1_4.dll').read()=='VISE'),('no settings line',"Your settings from" not in o)]
    # an older release's loader that never ran (no log): it goes, or Nerr 7 won't start and larp-more-better loads Kerosene twice
    old=b'MZ\0\0'+'ProductName\0ViceHook\0'.encode('utf-16-le'); other=b'MZ\0\0'+'ProductName\0Some Mod\0'.encode('utf-16-le')
    for i,(b_,gone) in enumerate(((old,True),(other,False))):
        r,z=base('nl^&%d'%i,1); d=r+r'\home\N'; nerr7(d); w(d+r'\runtime\mods\Kerosene.asi','old'); w(d+r'\runtime\mods\ViceHook.dll','old'); w(d+r'\runtime\bin\xinput1_4.dll',b_); rc,o=run(r,z,d,'/y'); out+=[('Nerr 7 loader that never ran %d'%i,rc==0 and has(d+r'\runtime\bin\xinput1_4.dll')!=gone or print(o))]
        r,z=base('ml%d'%i,1); d=r+r'\home\larp'; w(d+r'\bin\larp.exe'); w(d+r'\BUILD.txt','larp-more-better v0.6.3 for Windows x64\r\n'); w(d+r'\bin\xinput1_4.dll',b_); rc,o=run(r,z,d,'/y'); out+=[('larp-more-better loader that never ran %d'%i,rc==0 and has(d+r'\mods\Kerosene.asi') and has(d+r'\bin\xinput1_4.dll')!=gone or print(o))]
    r,z=base('n6',1); d=r+r'\home\N6'; w(d+r'\Nerr.exe'); w(d+r'\runtime\bin\larp.exe'); w(d+r'\runtime\options.ini','a = b\r\n'); rc,o=run(r,z,d,'/y'); out+=[('Nerr 6 old way',rc==0 and os.path.exists(d+r'\runtime\mods\Kerosene.asi') and os.path.exists(d+r'\runtime\bin\xinput1_4.dll') and open(d+r'\runtime\options.ini').read()=='a = b\n')]
    r,z=base('nf',1); d=r+r'\home\Desktop\Nerr-7.0'; nerr7(d,False); rc,o=run(r,z,'/y'); out+=[('fresh Nerr 7 found by itself',rc==0 and os.path.exists(d+r'\runtime\kerosene\Kerosene.asi'))]
    return out
# larp-more-better 0.9 (0.15.5, #570, #594): larp.exe beside larp-launcher.exe, made by Native Setup; no BUILD.txt.
def lmb9(d,setup=True):
    for f in ('larp-launcher.exe','larp_runtime.dll','larp_hal.dll','release-manifest.json',r'bin\fsr\a.dll',r'bin\xess\b.dll'): w(d+'\\'+f)
    w(d+r'\README.txt','LMB LAUNCHER v0.9.1\r\n')
    if setup:
        for f in ('larp.exe','larp-manifest.json','lmb.toml'): w(d+'\\'+f)
@test
def more_better_9():
    out=[]; NEW=b'NEW KEROSENE-VERSION:0.15.0-alpha:'
    good=lambda d: all(has(d+'\\mods\\'+f) for f in ('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png')) and open(d+r'\mods\Kerosene.asi','rb').read().startswith(NEW) and not has(d+r'\xinput1_4.dll') and not has(d+r'\bin\xinput1_4.dll')
    for n,arg,setup in (('m0','',True),('m1','',False),('m^&(2',r'\larp-launcher.exe',True),('m3',r'\larp.exe',True),('m4',r'\larp-launcher.exe',False)):
        r,z=base(n,1); d=r+r'\home\GTA [6]\LarpMoreBetter-0.9.1'; lmb9(d,setup); rc,o=run(r,z,d+arg,'/y')
        out+=[(n+' files, no loader',rc==0 and good(d) or print(o)),(n+' F4','menu with F4 (larp-more-better' in o)]
        rc,o=run(r,z,'/list'); out+=[(n+' listed','KEROSENE-INSTALL|larp-more-better|larp|'+d+'|'+d+r'\mods|0.15.0-alpha' in o or print(o))]
        for a in ('',r'\mods'): rc,o=run(r,z,'/which',d+a); out+=[(n+' which '+a,'|larp-more-better|larp|'+d+'|'+d+r'\mods|' in o or print(o))]
    # found by itself, before and after Native Setup, and beside an older one
    for n,setup in (('ma',True),('mb',False)):
        r,z=base(n,1); d=r+r'\home\Desktop\launchers\LarpMoreBetter-0.9.1'; lmb9(d,setup); rc,o=run(r,z,'/y'); out+=[(n+' found by itself',rc==0 and good(d) and 'Found larp-more-better' in o or print(o))]
    r,z=base('mc',1); d=r+r'\home\Desktop\LarpMoreBetter-0.9.1'; e=r+r'\home\Desktop\LarpMoreBetter-0.8.1'; lmb9(d); w(e+r'\larp-launcher.exe'); w(e+r'\bin\larp.exe'); w(e+r'\bin\BUILD.txt','LarpMoreBetter 0.8.1 for Windows x64\r\n'); rc,o=run(r,z,inp='1A'); out+=[('0.8 and 0.9 together',good(d) and good(e) or print(o))]
    # an older copy, with loaders beside larp.exe and in bin, and an older ViceHook in bin
    old=b'MZ\0\0'+'ProductName\0ViceHook\0'.encode('utf-16-le')
    for n,b_ in (('md',b'LOADER'),('me',old)):
        r,z=base(n,1); d=r+r'\home\LMB'; lmb9(d); w(d+r'\mods\Kerosene.asi','old'); w(d+r'\mods\ViceHook.dll','old'); w(d+r'\mods\ViceHookLoader.log'); w(d+r'\mods\Kerosene\settings.ini','mine'); w(d+r'\mods\other.asi','o'); w(d+r'\xinput1_4.dll',b_); w(d+r'\bin\xinput1_4.dll',b_); w(d+r'\bin\ViceHook.dll','older'); rc,o=run(r,z,d,'/y')
        out+=[(n+' loaders and stray ViceHook out',rc==0 and good(d) and not has(d+r'\bin\ViceHook.dll') or print(o)),(n+' settings and other mods stay',open(d+r'\mods\Kerosene\settings.ini').read()=='mine' and has(d+r'\mods\other.asi')),(n+' saved',sum('xinput1_4' in f for _,_,fs in os.walk(d+r'\Kerosene-backup') for f in fs)==2)]
    # another mod's file beside larp.exe stays, even with ViceHook's log there
    r,z=base('mf',1); d=r+r'\home\LMB'; lmb9(d); w(d+r'\xinput1_4.dll','VISE'); w(d+r'\mods\ViceHookLoader.log'); w(r+r'\home\mods\ViceHook.dll'); rc,o=run(r,z,d,'/y'); out+=[('another mod stays, and is named',rc==0 and open(d+r'\xinput1_4.dll').read()=='VISE' and "another mod's xinput1_4.dll" in o or print(o)),('a mods folder above is named','one folder up' in o and '"'+r+r'\home\mods"' in o)]
    # larp.exe copied into bin, as people were told to do for 0.15.0
    for n,arg in (('mg',''),('mh',r'\bin')):
        r,z=base(n,1); d=r+r'\home\LMB'; lmb9(d); w(d+r'\bin\larp.exe'); rc,o=run(r,z,d+arg,'/y'); out+=[(n+' larp.exe copied into bin',rc==0 and good(d) and 'larp-more-better' in o or print(o))]
    # not larp-more-better
    r,z=base('mi',1); d=r+r'\home\larp'; w(d+r'\bin\larp.exe'); w(d+r'\larp-launcher.exe'); w(d+r'\release-manifest.json'); rc,o=run(r,z,d,'/y'); out+=[('larp with a launcher stays larp',rc==0 and has(d+r'\bin\xinput1_4.dll') and 'larp|larp|' in open(r+r'\la\Kerosene\installs.txt').read())]
    r,z=base('mj',1); d=r+r'\home\x'; w(d+r'\larp-launcher.exe'); rc,o=run(r,z,d,'/y'); out+=[('a launcher alone is refused',rc==1 and not has(d+r'\mods') and 'larp-launcher.exe' in o)]
    r,z=base('mk',0); d=r+r'\home\LMB'; lmb9(d); rc,o=run(r,z,d,'/y'); out+=[('the other zip says so',rc==1 and '-larp.zip' in o and not has(d+r'\mods') or print(o))]
    return out
@test
def bandaid():
    r,z=base('bz',1); d=r+r'\home\B'; w(d+r'\Bandaid.exe'); w(d+r'\bin\larp.exe'); rc,o=run(r,z,d,'/y'); r2,z2=base('bz2',1); d2=r2+r'\home\B'; w(d2+r'\Bandaid.exe'); w(d2+r'\bin\larp.exe'); rc2,o2=run(r2,z2,d2+r'\Bandaid.exe','/y'); a=run(r,z,'/list')[1]
    return [('zip layout',rc==0 and os.path.exists(d+r'\mods\Kerosene.asi') and os.path.exists(d+r'\bin\xinput1_4.dll') and not os.path.exists(d+r'\xinput1_4.dll')),('exe dragged',rc2==0 and os.path.exists(d2+r'\bin\xinput1_4.dll')),('list','|bandaid|larp|'+d+'|' in a or print(a)),('no cargo text','cargo' not in o)]
@test
def coroq_reviewed():
    r,z=base('cr',0); pd=r+r'\prof'; w(pd+r'\Roaming\Coroq\settings',json.dumps(COROQ)); run(r,z,'coroq','/y',COROQ_PROFILE_DIR=pd.replace('\\','/')+'/'); j=json.load(open(pd+r'\Roaming\Coroq\settings',encoding='utf-8')); out=[('slashes in COROQ_PROFILE_DIR',j['scriptHooks']==[pd+r'\Local\Coroq\kerosene\ViceHook.dll'] or print(j['scriptHooks']))]
    r,z=base('cq',0); q=json.loads(json.dumps(COROQ)); q['library'][0]['scriptHooks']=['E:\\x.dll']; cset(r,q); run(r,z,'coroq','/y'); out+=[('resting own list too',len(cget(r)['library'][0]['scriptHooks'])==2)]; return out
@test
def darner_copies():
    out=[]
    new=lambda m: has(m+r'\Kerosene.asi') and open(m+r'\Kerosene.asi','rb').read().startswith(b'NEW')
    r,z=base('d1',0); d=r+r'\home\GTA6'; w(d+r'\darner.exe'); w(d+r'\mods\Kerosene.asi','old'); w(d+r'\mods\ViceHook.dll','old'); w(d+r'\mods\Kerosene\settings.ini','mine'); w(d+r'\mods\addon.asi','o'); D=r+r'\la\darner\mods'
    rc,o=run(r,z,d,'/y'); out+=[('copy beside darner.exe updated in place',rc==0 and new(d+r'\mods') and open(d+r'\mods\ViceHook.dll').read()=='NEWVH'),('its settings and addon stay',open(d+r'\mods\Kerosene\settings.ini').read()=='mine' and has(d+r'\mods\addon.asi')),('new in darner',new(D)),('said',"darner loads this one first" in o)]
    a=run(r,z,'/list')[1]; out+=[('both listed',a.count('INSTALL|darner|')==2 or print(a))]
    r,z=base('d2',0); w(r+r'\home\G\Sub\darner.exe'); w(r+r'\home\G\mods\Kerosene.asi','old'); D=r+r'\la\darner\mods'; w(D+r'\Kerosene\settings.ini','newer'); w(r+r'\home\G\mods\Kerosene\settings.ini','older'); rc,o=run(r,z,r+r'\home\G\Sub\darner.exe','/y'); out+=[('folder above',rc==0 and new(r+r'\home\G\mods') and new(D)),('both keep their settings',open(D+r'\Kerosene\settings.ini').read()=='newer' and open(r+r'\home\G\mods\Kerosene\settings.ini').read()=='older')]
    r,z=base('d5',1); d=r+r'\home\Two'; w(d+r'\vodka.exe'); run(r,z,d,'/y'); w(d+r'\darner.exe'); z0=r+r'\zip0'; zipd(z0,0); rc,o=run(r,z0,d+r'\darner.exe','/y'); out+=[("Vodka's copy in the same folder stays",rc==0 and new(d+r'\mods') and '|Vodka|larp|'+d+'|' in run(r,z,'/list')[1])]
    r,z=base('d3',0); h=r+r'\home\Picked'; w(r+r'\la\darner\folders.txt','DARNER_HOME='+h+'\n'); w(h+r'\darner-settings.txt','A=1\n'); w(h+r'\mods\Kerosene.asi','old'); w(h+r'\mods\Kerosene\settings.ini','mine'); rc,o=run(r,z,'darner','/y'); D=r+r'\la\darner\mods'; out+=[('picked home: settings copied',rc==0 and new(D) and new(h+r'\mods') and open(D+r'\Kerosene\settings.ini').read()=='mine'),('line in its settings','DARNER_MODS=1' in open(h+r'\darner-settings.txt').read())]
    a=run(r,z,'/list')[1]; out+=[('listed', '|darner|vd|darner|'+D+'|' in a or print(a)),('home pasted','|darner|vd|darner|'+D+'|' in run(r,z,'/which',h)[1])]
    r,z=base('d4',0); shutil.copytree(z,r+r'\home\GTA6'); d=r+r'\home\GTA6'; w(d+r'\darner.exe'); rc,o=run(r,d,d,'/y'); out+=[('zip extracted beside darner.exe: kept',rc==0 and has(d+r'\mods\Kerosene.asi') and has(r+r'\la\darner\mods\Kerosene.asi'))]
    return out
@test
def bogdy():
    out=[]
    for i,(l,a) in enumerate(((0,''),(1,''),(0,r'\victory-amd.exe'),(1,r'\victory-amd.exe'),(0,r'\mods'))):
        r,z=base('b%d'%i,l); d=r+r'\home\Bog & dy'; w(d+r'\victory-amd.exe'); w(d+r'\mods\BogdyMenu.asi','bm'); rc,o=run(r,z,d+a,'/y')
        out+=[('b%d in'%i,rc==0 and has(d+r'\mods\Kerosene.asi') and not has(r+r'\la\victory\mods') and not has(d+r'\xinput1_4.dll')),('b%d its menu left, said'%i,has(d+r'\mods\BogdyMenu.asi') and 'set its menu to Off' in o),('b%d list'%i,'|VIctory Bogdy|any|'+d+'|'+d+r'\mods|' in run(r,z,'/list')[1]),('b%d which'%i,'|VIctory Bogdy|any|'+d+'|' in run(r,z,'/which',d+r'\mods')[1])]
    return out
@test
def vodka_forks():
    out=[]
    for n,x in (('Vodka Continued','vodka-continued.exe'),('Tequila','tequila.exe'),('Vodka','vodka.exe')):
        r,z=base('v'+x[:9],1); d=r+r'\home\V'; w(d+'\\'+x); rc,o=run(r,z,d+'\\'+x,'/y'); out+=[(n+' launcher','|'+n+'|larp|'+d+'|' in run(r,z,'/which',d+'\\'+x[:-4]+'-launcher.exe')[1] or not w(d+'\\'+x[:-4]+'-launcher.exe') and '|'+n+'|larp|'+d+'|' in run(r,z,'/which',d+'\\'+x[:-4]+'-launcher.exe')[1]),(n+' in',rc==0 and has(d+r'\mods\Kerosene.asi') and has(d+r'\xinput1_4.dll')),(n+' list','|'+n+'|larp|'+d+'|' in run(r,z,'/list')[1])]
    r,z=base('vA',1); d=r+r'\la\vodka-continued'; w(d+r'\vodka-continued.exe'); rc,o=run(r,z,'/y'); out+=[('Americas Launcher folder found',rc==0 and has(d+r'\mods\Kerosene.asi'))]
    r,z=base('vD',1); d=r+r'\la\AmericasLauncher\sources\vodka\target\release'; w(d+r'\vodka.exe'); w(d+r'\deps\vodka.exe'); rc,o=run(r,z,d+r'\deps','/y'); out+=[('deps: the folder above',rc==0 and has(d+r'\mods\Kerosene.asi') and not has(d+r'\deps\mods'))]
    return out
@test
def tequila_native():
    # Its native version runs from native\tequila.exe; both versions load the mods beside the tequila.exe above it (0.15.5).
    def teq(d):
        for f in ('tequila.exe','tequila-launcher.exe',r'native\tequila.exe',r'native\tequila-native.exe'): w(d+'\\'+f)
    out=[]
    for i,a in enumerate((r'\native\tequila.exe',r'\native','\\native\\',r'\tequila.exe',r'\tequila-launcher.exe','',None)):
        r,z=base('tn%d'%i,1); d=r+r'\home\Desktop\Te & q'; teq(d); rc,o=run(r,z,*([d+a] if a is not None else []),'/y'); l=run(r,z,'/list')[1]
        out+=[('tequila %s: beside the main program'%a,rc==0 and has(d+r'\mods\Kerosene.asi') and has(d+r'\xinput1_4.dll') and not has(d+r'\native\mods') and not has(d+r'\native\xinput1_4.dll') or print(o)),('tequila %s: listed once'%a,l.count('KEROSENE-INSTALL|')==1 and '|Tequila|larp|'+d+'|'+d+r'\mods|' in l)]
        out+=[('tequila %s: which'%a,a is None or '|Tequila|larp|'+d+'|' in run(r,z,'/which',d+a)[1])]
    for i,mine in enumerate((False,True)):
        r,z=base('to%d'%i,1); d=r+r'\home\T'; teq(d); n=d+r'\native'
        w(n+r'\mods\Kerosene.asi','old'); w(n+r'\mods\ViceHook.dll','old'); w(n+r'\mods\ViceHookLoader.log'); w(n+r'\mods\Kerosene\settings.ini','native'); w(n+r'\mods\other.asi','other'); w(n+r'\xinput1_4.dll','old loader')
        if mine: w(d+r'\mods\Kerosene\settings.ini','mine')
        w(r+r'\la\Kerosene\installs.txt','Tequila|larp|'+n+'|'+n+'\\mods\r\n'); rc,o=run(r,z,n,'/y'); s=open(d+r'\mods\Kerosene\settings.ini').read() if has(d+r'\mods\Kerosene\settings.ini') else ''
        out+=[('tequila: 0.15.0 in native comes along'+' (settings there already)'*mine,rc==0 and s==('mine' if mine else 'native') and has(d+r'\mods\Kerosene.asi') and not has(n+r'\mods\Kerosene.asi') and not has(n+r'\mods\ViceHook.dll') and not has(n+r'\xinput1_4.dll') and has(n+r'\mods\other.asi') or print(rc,o)),('tequila: then listed once',run(r,z,'/list')[1].count('KEROSENE-INSTALL|')==1)]
    r,z=base('tv',1); d=r+r'\home\native'; w(d+r'\vodka.exe'); rc,o=run(r,z,d,'/y'); out+=[('a Vodka in a folder called native stays where it is',rc==0 and has(d+r'\mods\Kerosene.asi'))]
    return out
@test
def lucia_review():
    out=[]
    r,z=base('r1',0); p=r+r'\home\Launchers'; lucia(p); D=r+r'\la\darner\mods'
    for n in ('darner','foxhound'): w(p+'\\'+n+'\\'+n+'.exe'); run(r,z,p+'\\'+n,'/y'); out+=[(n+' beside the launcher is not DarlingLucia',not has(p+r'\Data\Mods'))]
    out+=[('they got theirs',has(D+r'\Kerosene.asi') and has(r+r'\la\victory\mods\Kerosene.asi'))]
    r,z=base('r2',0); lucia(z); w(z+r'\victory-amd.exe'); w(z+r'\darner'); w(z+r'\victory'); rc,o=run(r,z,'darner','/y'); out+=[('names stay names',has(D.replace('\\r1\\','\\r2\\')+r'\Kerosene.asi') and not has(z+r'\Data\Mods'))]
    r,z=base('r3',0); d=r+r'\home\All'; lucia(d); w(d+r'\darner.exe'); w(d+r'\victory-amd.exe'); rc,o=run(r,z,d+r'\darner.exe','/y'); out+=[('a dragged darner.exe is darner',has(r+r'\la\darner\mods\Kerosene.asi') and not has(d+r'\Data\Mods') and not has(d+r'\mods') or print(o))]
    r,z=base('r4',0); d=r+r'\home\DL'; far=r+'\\\u4e2d\u6587'; lucia(d,dataDir=far); rc,o=run(r,z,d,'/y',cp=437); out+=[('data folder this window cannot name: stops',rc==1 and "can't pass on" in o and sorted(os.listdir(r))==['home','la','ra','tmp','zip'] or print(rc,o,os.listdir(r)))]
    r,z=base('r4u',0); d=r+r'\home\DL'; far=r+'\\\u4e2d\u6587'; lucia(d,dataDir=far); rc,o=run(r,z,d,'/y',cp=65001); out+=[('data folder a UTF-8 window can name: goes there',rc==0 and has(far+r'\Mods\Kerosene.asi') and sorted(os.listdir(r))==['home','la','ra','tmp','zip','\u4e2d\u6587'] or print(rc,o,os.listdir(r)))]
    r,z=base('r5',0); d=r+r'\home\DL'; lucia(d); os.makedirs(d+r'\Data\Mods'); rc,o=run(r,z,d+'\\Data\\Mods\\','/y'); out+=[('trailing backslash',rc==0 and has(d+r'\Data\Mods\Kerosene.asi'))]
    r,z=base('r6',0); d=r+r'\home\DL'; lucia(d); w(d+r'\Data\launcher-settings.json','{broken'); rc,o=run(r,z,d,'/y'); out+=[('broken settings: its own text',"couldn't be changed" in o and 'Profile switched' not in o)]
    r,z=base('r7',0); od=r+r'\od'; lucia(od+r'\Desktop\DL'); rc,o=run(r,z,inp='1Y',ONEDRIVE=od); out+=[('OneDrive desktop',has(od+r'\Desktop\DL\Data\Mods\Kerosene.asi') or print(o))]
    r,z=base('r8',0); w(r+r'\home\x\victory-amd.exe'); rc,o=run(r,z,r+r'\home\x','/y'); out+=[('Bogdy without its menu: nothing to say','ONE MORE' not in o and 'Until then' not in o and rc==0)]
    return out
@test
def coroq_review():
    out=[]
    r,z=base('q1',0); cset(r,COROQ); os.makedirs(r+r'\la\Coroq\mods'); rc,o=run(r,z,r+r'\la\Coroq\mods','/y'); out+=[('its mods folder means Coroq',rc==0 and has(r+r'\la\Coroq\kerosene\Kerosene.asi') and not has(r+r'\la\Coroq\mods\Kerosene.asi'))]
    r,z=base('q2',0); cset(r,COROQ); rc,o=run(r,z,r+'\\la\\Coroq\\','/y'); out+=[('trailing backslash',rc==0 and has(r+r'\la\Coroq\kerosene\Kerosene.asi') or print(o))]
    r,z=base('q3',0); cset(r,COROQ); rc,o=run(r,z,inp='2coroq\r\n'); out+=[('typed at the prompt',has(r+r'\la\Coroq\kerosene\Kerosene.asi') or print(o))]
    r,z=base('q4 & ^x',0); cset(r,'{}'); rc,o=run(r,z,'coroq','/y'); H=r+r'\la\Coroq\kerosene\ViceHook.dll'; out+=[('path printed whole','"'+H+'"' in o and rc==0 or print(o))]
    r,z=base('q5',0); j=json.loads(json.dumps(COROQ)); j['library'][0]['scriptHooks']=['C:\\%d.dll'%i for i in range(16)]; cset(r,j); rc,o=run(r,z,'coroq','/y'); g=cget(r); out+=[('a full resting list blocks nothing',len(g['scriptHooks'])==1 and g['library']==j['library'])]
    r,z=base('q6',0); cset(r,COROQ); f=r+r'\ra\Coroq\settings'; os.chmod(f,0o444); rc,o=run(r,z,'coroq','/y'); os.chmod(f,0o666); out+=[('read-only: nothing left behind',os.listdir(r+r'\ra\Coroq')==['settings'] and 'ONE MORE STEP' in o)]
    r,z=base('q7',0); old=r+r'\home\old'; w(old+r'\ViceHookCoroq.dll'); w(old+r'\Kerosene\settings.ini','mine'); cset(r,dict(COROQ,scriptHooks=[old+r'\ViceHookCoroq.dll'])); rc,o=run(r,z,'coroq','/y'); out+=[('settings of an older place kept',open(r+r'\la\Coroq\kerosene\Kerosene\settings.ini').read()=='mine' and has(old+r'\Kerosene\settings.ini'))]
    return out
def feed(r):
    import zipfile,hashlib
    f=r+r'\feed'; v='0.15.0-alpha'; names=[]
    for l,n in ((0,'victory-darner'),(1,'larp')):
        d=f+r'\p%d'%l; zipd(d,l); names.append('Kerosene-%s-%s.zip'%(v,n))
        for x in ('install.bat','update.bat'):
            b=open(d+'\\'+x,'rb').read().replace(b'{VERSION}',v.encode()); w(d+'\\'+x,b); w(d+r'\mods\Kerosene'+('\\updater' if x[0]=='i' else '')+'\\'+x,b)
        with zipfile.ZipFile(f+'\\'+names[-1],'w') as Z:
            for a,_,fs in os.walk(d):
                for x in fs: Z.write(a+'\\'+x,os.path.relpath(a+'\\'+x,d))
    s='Kerosene-%s-SHA256SUMS.txt'%v; w(f+'\\'+s,''.join(hashlib.sha256(open(f+'\\'+n,'rb').read()).hexdigest()+'  '+n+'\r\n' for n in names)); names.append(s)
    w(f+r'\github.json',json.dumps([{'tag_name':'v'+v,'draft':False,'prerelease':False,'assets':[{'name':n,'size':os.path.getsize(f+'\\'+n),'browser_download_url':f+'\\'+n} for n in names]}]))
def update(r,bat,*a,cwd=None,procs='kerosene-test-game.exe'):
    c='""'+bat+'" '+' '.join('"%s"'%x if '\\' in x else x for x in a)+' /nopause"'
    p=subprocess.run('cmd /d /c '+c,env=env(r,KEROSENE_UPDATE_FEED=r+r'\feed',KEROSENE_UPDATE_PROCS=procs,KEROSENE_TEST_NO_BROWSER='1'),cwd=cwd,input=b'',capture_output=True,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW); return p.returncode,(p.stdout+p.stderr).decode('mbcs')
def aged(m):
    w(m+r'\Kerosene.asi',b'OLD KEROSENE-VERSION:0.14.5-alpha: [Kerosene] Despawn Previous')
@test
def update_darner():
    out=[]; new=lambda m: open(m+r'\Kerosene.asi','rb').read().startswith(b'NEW')
    r,z=base('u1',0); feed(r); h=r+r'\home\Picked'; w(r+r'\la\darner\folders.txt','DARNER_HOME='+h+'\n'); w(h+r'\darner-settings.txt','A=1\n'); K_=h+r'\mods\Kerosene'; aged(h+r'\mods'); w(h+r'\mods\ViceHook.dll','old'); w(K_+r'\settings.ini','mine'); w(r+r'\la\Kerosene\installs.txt','darner|vd|darner|'+h+'\\mods\r\n')
    for x,y in (('update.bat','update.bat'),('install.bat','updater\\install.bat')): os.makedirs(K_+r'\updater',exist_ok=True); shutil.copy(r+'\\feed\\p0\\'+x,K_+'\\'+y)
    rc,o=update(r,K_+r'\update.bat','/y',cwd=K_); out+=[('run from the old folder itself',rc==0 and 'FAILED' not in o and 'cannot find' not in o and new(r+r'\la\darner\mods') and new(h+r'\mods') and has(K_+r'\update.bat') or print(o))]
    rc,o=update(r,K_+r'\update.bat','/check',cwd=K_); out+=[('then up to date',rc==0 and 'older' not in o.lower().replace('older than','') or print(o))]
    return out
@test
def update_nerr():
    r,z=base('u2',1); feed(r); d=r+r'\home\N'; nerr7(d); R=d+r'\runtime'; aged(R+r'\mods'); w(R+r'\mods\ViceHook.dll','old'); K_=R+r'\mods\Kerosene'; w(K_+r'\settings.ini','mine'); os.makedirs(K_+r'\updater')
    for x,y in (('update.bat','update.bat'),('install.bat','updater\\install.bat')): shutil.copy(r+'\\feed\\p1\\'+x,K_+'\\'+y)
    w(r+r'\la\Kerosene\installs.txt','Nerr|larp|'+R+'|'+R+'\\mods\r\n'); rc,o=update(r,K_+r'\update.bat','/y',cwd=K_)
    out=[('moved to its new folder, said right',rc==0 and 'FAILED' not in o and 'Nerr 7' in o and 'menu F11' in o and has(R+r'\kerosene\Kerosene.asi') and 'trainer = kerosene' in open(R+r'\options.ini').read() or print(o))]
    rc,o=update(r,r+r'\la\none' if 0 else R+r'\kerosene\Kerosene\update.bat','/check'); out+=[('one copy left, up to date',rc==0 and o.count('Nerr')>=1 and '0.14.5' not in o or print(o))]
    return out
@test
def update_more_better_9():
    out=[]
    for n,kind in (('v1','larp-more-better'),('v2','LARP-More-Better'),('v3','larp')):  # as install.bat, the app and an older install.bat note it
        r,z=base(n,1); feed(r); d=r+r'\home\Moon (1)\LarpMoreBetter-0.9.1'; lmb9(d); H=d+r'\mods'; aged(H); w(H+r'\ViceHook.dll','old'); w(H+r'\Kerosene\settings.ini','mine'); w(d+r'\xinput1_4.dll','LOADER')
        w(r+r'\la\Kerosene\installs.txt',kind+'|larp|'+d+'|'+H+'\r\n'); rc,o=update(r,r+r'\feed\p1\update.bat','/check'); out+=[(n+' /check changes nothing',has(d+r'\xinput1_4.dll') and 'mine'==open(H+r'\Kerosene\settings.ini').read())]
        rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[(n+' updated, loader out, settings kept',rc==0 and 'Updated ' in o and 'FAILED' not in o and not has(d+r'\xinput1_4.dll') and not has(d+r'\bin\xinput1_4.dll') and open(H+r'\Kerosene\settings.ini').read()=='mine' and open(H+r'\Kerosene.asi','rb').read()==open(r+r'\feed\p1\mods\Kerosene.asi','rb').read() or print(o))]
    # its folder named to update.bat, without Kerosene in it yet
    r,z=base('v4',1); feed(r); d=r+r'\home\LMB'; lmb9(d,False); rc,o=update(r,r+r'\feed\p1\update.bat',d,'/y'); out+=[('named, not installed yet',rc==0 and has(d+r'\mods\Kerosene.asi') and not has(d+r'\bin\xinput1_4.dll') or print(o))]
    return out
@test
def update_knows_no_place():
    # the installer beside update.bat is older than the emulator's new layout: the newest release's looks too (#570)
    out=[]; blind=open(K+r'\release\install.bat','rb').read().replace(b':is_lmb9\r\n',b':is_lmb9\r\nexit /b 1\r\n'); assert blind.count(b':is_lmb9\r\nexit')==1
    def made(n):
        r,z=base(n,1); feed(r); d=r+r'\home\LarpMoreBetter-0.9.1'; lmb9(d); H=d+r'\mods'; aged(H); w(H+r'\Kerosene\settings.ini','mine'); shutil.copy(r+r'\feed\p1\update.bat',H+r'\Kerosene\update.bat'); w(H+r'\Kerosene\updater\install.bat',blind); return r,d,H
    new=lambda H: open(H+r'\Kerosene.asi','rb').read().startswith(b'NEW')
    r,d,H=made('w1'); rc,o=update(r,H+r'\Kerosene\update.bat','/check'); out+=[('/check downloads nothing',rc==1 and 'Downloading' not in o and not new(H) or print(o))]
    rc,o=update(r,H+r'\Kerosene\update.bat','/y',cwd=H+r'\Kerosene'); out+=[('found by the newest installer',rc==0 and 'Looking again' in o and 'FAILED' not in o and new(H) and open(H+r'\Kerosene\settings.ini').read()=='mine' or print(o))]
    r,d,H=made('w2'); rc,o=update(r,H+r'\Kerosene\update.bat',d,'/y'); out+=[('its folder named',rc==0 and new(H) or print(o))]
    r,d,H=made('w3'); w(r+r'\home\docs\a.txt'); rc,o=update(r,H+r'\Kerosene\update.bat',r+r'\home\docs','/y'); out+=[('another folder is still refused',rc==1 and "isn't a folder Kerosene installs into" in o and not new(H) and not has(r+r'\home\docs\mods') or print(o))]
    r,d,H=made('w4'); os.remove(r+r'\feed\Kerosene-0.15.0-alpha-larp.zip'); rc,o=update(r,H+r'\Kerosene\update.bat','/y'); out+=[('no download: says so, changes nothing',rc==1 and "Couldn't find Kerosene" in o and not new(H) or print(o))]
    r,z=base('w5',1); feed(r); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('the newest one itself looks once',rc==1 and 'Downloading' not in o or print(o))]
    return out
@test
def vodka_continued():
    # 0.15.5, against 1.1.3: its own SDL3.dll and launcher, unpacked over a Vodka folder, VISE's xinput1_4.dll, and update.bat
    out=[]
    for n,x in (('c1',r'\vodka-continued-launcher.exe'),('c2 (x) & y','')):
        r,z=base('v'+n,1); d=r+r'\home\VC'+n; w(d+r'\vodka-continued.exe',b'MZ PlayStation pad connected'); w(d+r'\vodka-continued-launcher.exe'); w(d+r'\SDL3.dll',b'THEIRS'); w(d+r'\vodka.exe'); rc,o=run(r,z,d+x,'/y')
        out+=[(n+' in',rc==0 and has(d+r'\mods\Kerosene.asi') and open(d+r'\xinput1_4.dll','rb').read()==b'LOADER' and 'beside vodka-continued.exe' in o or print(o)),(n+' its SDL3.dll stays',open(d+r'\SDL3.dll','rb').read()==b'THEIRS'),(n+' listed once, by name',(lambda t: t.count('KEROSENE-INSTALL|')==1 and '|Vodka Continued|larp|'+d+'|' in t)(run(r,z,'/list')[1]))]
    r,z=base('vv',1); d=r+r'\home\VC'; w(d+r'\vodka-continued.exe'); w(d+r'\xinput1_4.dll',b'VISE'); w(d+r'\vise_core.dll'); rc,o=run(r,z,d,inp='N'); out+=[("VISE's loader stays on No",'Quit Game' in o and open(d+r'\xinput1_4.dll','rb').read()==b'VISE' and not has(d+r'\mods\Kerosene.asi') or print(o))]
    rc,o=run(r,z,d,inp='Y'); out+=[('and is saved on Yes',rc==0 and open(d+r'\xinput1_4.dll','rb').read()==b'LOADER' and any(open(os.path.join(p_,f),'rb').read()==b'VISE' for p_,_,fs in os.walk(d+r'\Kerosene-backup') for f in fs) or print(o))]
    r,z=base('vu',1); feed(r); d=r+r'\home\VC'; w(d+r'\vodka-continued.exe'); H=d+r'\mods'; aged(H); w(H+r'\Kerosene\settings.ini','mine'); w(d+r'\xinput1_4.dll',b'LOADER')
    shutil.copy(K+r'\release\update.bat',H+r'\Kerosene\update.bat'); w(H+r'\Kerosene\updater\install.bat',open(K+r'\release\install.bat','rb').read()); rc,o=update(r,H+r'\Kerosene\update.bat','/y',cwd=H+r'\Kerosene')
    out+=[('its own update.bat',rc==0 and 'Vodka Continued' in o and open(H+r'\Kerosene.asi','rb').read().startswith(b'NEW') and open(H+r'\Kerosene\settings.ini').read()=='mine' or print(o))]
    return out
@test
def update_rest():
    out=[]
    r,z=base('u3!x',1); feed(r); cset(r,COROQ); H=r+r'\la\Coroq\kerosene'; run(r,z,'coroq','/y'); aged(H); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('Coroq, ! in the path',rc==0 and 'Updated Coroq' in o and 'ONE MORE' not in o or print(o))]
    r,z=base('u4',1); feed(r); H=r+r'\la\Coroq\kerosene'; cset(r,COROQ); run(r,z,'coroq','/y'); aged(H); os.remove(r+r'\ra\Coroq\settings'); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('a step left is said at the end',o.count('ONE MORE STEP')>=2 and 'Not finished yet' in o[o.rfind('====='):] or print(o))]
    r,z=base('u5',1); feed(r); d=r+r'\home\SHADDER-v12.0'; E=d+r'\engine'; w(d+r'\Shadder.exe'); w(E+r'\shadder-v12-engine.exe'); w(E+r'\larp.exe'); rc,o=run(r,z,d,'/y'); m=E+r'\mods'; ok=has(m+r'\Kerosene.asi')
    if ok: os.remove(m+r'\Kerosene.asi')
    a=run(r,z,'/list')[1]; out+=[('SHADDER whose .asi its Play took out is found',ok and '|SHADDER|' in a or print(rc,o,a))]
    return out
@test
def suspect_all():
    out=[]; HK=lambda r,n='Suspect': r+r'\la\%s\mods\Kerosene.asi'%n
    for larp in (0,1):
        r,z=base('su%d'%larp,larp); w(r+r'\la\Suspect\launcher\config.json','{}'); rc,o=run(r,z,'suspect','/y'); H=r+r'\la\Suspect\mods'
        out+=[('in',rc==0 and all(has(H+'\\'+f) for f in ('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png')) and 'F6 with Suspect Native' in o or print(o)),('no loader',not has(r+r'\la\Suspect\xinput1_4.dll'))]
        rc,o=run(r,z,'/list'); out+=[('listed','KEROSENE-INSTALL|Suspect|any|suspect|'+H+'|' in o or print(o))]
        for a in ('suspect',H,r+r'\la\Suspect'): rc,o=run(r,z,'/which',a); out+=[('which '+a[-8:],'|Suspect|any|suspect|'+H+'|' in o or print(o))]
        r,z=base('sf%d'%larp,larp); w(r+r'\la\Suspect\launcher\config.json','{}'); rc,o=run(r,z,'/y'); out+=[('found by itself',rc==0 and has(HK(r)) or print(o))]
        for n,exe in (('sa','Suspect-Launcher.exe'),('sb ^&(q)','Suspect-Launcher (1).exe'),('sc','suspect-native.exe')):
            r,z=base(n+str(larp),larp); d=r+r'\home\get'; w(d+'\\'+exe)
            for i,a in enumerate((d,d+'\\'+exe)): shutil.rmtree(r+r'\la\Suspect',ignore_errors=True); rc,o=run(r,z,a,'/y'); out+=[(n+' given %d'%i,rc==0 and has(HK(r)) or print(o))]
    r,z=base('sd',0); d=r+r'\home\get'; w(d+r'\Suspect-Launcher.exe'); w(d+r'\darner.exe'); rc,o=run(r,z,d,'/y'); out+=[('darner beside it is meant',rc==0 and has(HK(r,'darner')) and not has(HK(r)) or print(o))]
    # where its data folder is
    r,z=base('se',0); f=r+r'\far away'; os.makedirs(f); w(r+r'\la\Suspect\home.txt',b'\xef\xbb\xbf'+f.encode()+b'\r\n'); rc,o=run(r,z,'suspect','/y'); out+=[('the folder home.txt names',rc==0 and has(f+r'\mods\Kerosene.asi') and not has(HK(r)) or print(o))]
    r,z=base('sg',0); w(r+r'\la\Suspect\home.txt','Z:\\gone'); rc,o=run(r,z,'suspect','/y'); out+=[('one that is not there: stops',rc==1 and "can't use that folder" in o and not has(HK(r)) or print(o)),('and is not found by itself',run(r,z,'/y')[0]==1)]
    r,z=base('sh',0); rc,o=run(r,z,'suspect','/y',SUSPECT_HOME=r+r'\own'); out+=[('SUSPECT_HOME',rc==0 and has(r+r'\own\mods\Kerosene.asi') or print(o))]
    r,z=base('si',0); os.makedirs(r+r'\la\VIctorySuspect\versions'); rc,o=run(r,z,'suspect','/y'); out+=[('the older name',rc==0 and has(HK(r,'VIctorySuspect')) or print(o))]
    r,z=base('sj',0); os.makedirs(r+r'\la\VIctorySuspect\versions'); os.makedirs(r+r'\la\Suspect\native'); w(r+r'\la\Suspect\launcher\home.lock'); rc,o=run(r,z,'suspect','/y'); out+=[('both, the new one in use',rc==0 and has(HK(r)) and not has(HK(r,'VIctorySuspect')) or print(o))]
    r,z=base('sk',0); os.makedirs(r+r'\la\VIctorySuspect\data'); os.makedirs(r+r'\la\Suspect'); rc,o=run(r,z,'suspect','/y'); out+=[('both, the older one has the saves',rc==0 and has(HK(r,'VIctorySuspect')) or print(o))]
    r,z=base('sl',0); H=r+r'\la\Suspect\mods'; w(H+r'\Kerosene.asi.disabled'); w(H+r'\theirs.asi.disabled'); rc,o=run(r,z,'suspect','/y'); out+=[('switched off: on again, others left',rc==0 and has(HK(r)) and not has(H+r'\Kerosene.asi.disabled') and has(H+r'\theirs.asi.disabled') or print(o))]
    return out
@test
def leila_all():
    out=[]
    for larp in (0,1):
        r,z=base('le%d'%larp,larp); w(r+r'\ra\Leila\config.json','{}'); rc,o=run(r,z,'/y'); H=r+r'\la\Leila\mods'
        out+=[('found by itself',rc==0 and has(H+r'\Kerosene.asi') and has(H+r'\ViceHook.dll') and 'menu with F3' in o or print(o))]
        rc,o=run(r,z,'/list'); out+=[('listed','KEROSENE-INSTALL|Leila|any|leila|'+H+'|' in o or print(o))]
        for n,exe in (('lea','leila.exe'),('leb ^&(q)','leila (1).exe')):
            r,z=base(n+str(larp),larp); d=r+r'\home\get'; w(d+'\\'+exe); H=r+r'\la\Leila\mods'
            for i,a in enumerate((d,d+'\\'+exe,'leila')): shutil.rmtree(r+r'\la\Leila',ignore_errors=True); rc,o=run(r,z,a,'/y'); out+=[(n+' given %d'%i,rc==0 and has(H+r'\Kerosene.asi') or print(o))]
    r,z=base('lec',0); I=r+r'\my games\Leila'; w(r+r'\ra\Leila\config.json',json.dumps({'installDir':I})); w(I+r'\engines\mods\Kerosene.asi',b'OLD KEROSENE-VERSION:0.14.0-alpha:'); w(I+r'\engines\abc\mods\other.asi'); rc,o=run(r,z,'leila','/y')
    out+=[('a copy Leila loads first is updated too',rc==0 and open(I+r'\engines\mods\Kerosene.asi','rb').read().startswith(b'NEW') and has(r+r'\la\Leila\mods\Kerosene.asi') and not has(I+r'\engines\abc\mods\Kerosene.asi') or print(o))]
    r,z=base('led',0); w(r+r'\ra\Leila\config.json','{broken'); rc,o=run(r,z,'leila','/y'); out+=[('a broken settings file does not matter',rc==0 and has(r+r'\la\Leila\mods\Kerosene.asi') or print(o))]
    r,z=base('lef',0); w(r+r'\ra\Leila\config.json','{}'); w(r+r'\la\Suspect\launcher\x'); cset(r,COROQ); rc,o=run(r,z,inp='1A'); out+=[('all three from the list',all(has(r+'\\la\\'+p+r'\Kerosene.asi') for p in (r'Leila\mods',r'Suspect\mods',r'Coroq\kerosene')) or print(o))]
    r,z=base('leg',0); feed(r)
    for a,H in (('leila',r+r'\la\Leila\mods'),('suspect',r+r'\la\Suspect\mods')): run(r,z,a,'/y'); aged(H)
    rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('update.bat',rc==0 and 'Updated Leila' in o and 'Updated Suspect' in o and 'F3' in o and all(open(r+'\\la\\'+n+r'\mods\Kerosene.asi','rb').read().startswith(b'NEW') for n in ('Leila','Suspect')) or print(o))]
    return out
@test
def shadder_native():
    r,z=base('sn',1); d=r+r'\home\SHADDER-Native'; E=d+r'\engine'; w(d+r'\Shadder.exe')
    for f in ('shadder-native.exe','shadder-classic.exe',r'nort\shadder-nort-engine.exe',r'mods\Kerosene.asi',r'mods-optional\Kerosene.asi',r'mods-optional\ViceHook.dll'): w(E+'\\'+f,b'OLD')
    rc,o=run(r,z,'/y'); I=d+r'\shadder-native.ini'
    out=[('found and in',rc==0 and all(open(E+'\\'+m+r'\Kerosene.asi','rb').read().startswith(b'NEW') for m in ('mods','mods-optional')) or print(o)),('its own settings file',has(I) and 'ModMenu=kerosene' in open(I).read() and len([f for f in os.listdir(d) if f.endswith('.ini')])==1 or print(os.listdir(d)))]
    rc,o=run(r,z,'/which',E+r'\mods'); return out+[('which','|SHADDER|larp|'+d+'|' in o or print(o))]
@test
def gimzzy_v6():
    r,z=base('gz',1); d=r+r'\far\Gimzzy ^&(x)'; w(d+r'\bin\larp.exe',b'larp xinput1_4.dll'); w(r+r'\la\Gimzzy-Launcher\install.txt',b'\xef\xbb\xbf'+d.encode()); rc,o=run(r,z,'/y'); out=[('found by its setup\'s note',rc==0 and has(d+r'\mods\Kerosene.asi') and has(d+r'\bin\xinput1_4.dll') or print(o))]
    r,z=base('gy',1); w(r+r'\la\Gimzzy-Launcher\install.txt','Z:\\gone'); rc,o=run(r,z,'/y'); return out+[('a folder that is gone is passed over',rc==1 and "Couldn't find" in o or print(o))]
@test
def own_folders():
    # clancy-larp, Mandy, vcrr, Kestrel Next, ReVIve: %LOCALAPPDATA%\\<theirs>\\mods, by word, program, folder and by itself
    out=[]
    for i,(word,name,home,exe,starter,key) in enumerate((('clancy','clancy-larp','clancy',r'bin\clancy.exe','Clancy Launcher.exe','F4, or F6'),('mandy','Mandy','leonida','leonida.exe','mandy-launcher.exe','F2'),('vcrr','vcrr','vcrr',r'bin\vcrr.exe','vcrr-launcher.exe','F4'),
            ('kestrel','Kestrel Next','kestrel-next','kestrel-next.exe','start-kestrel-next.cmd','F4'),('revive','ReVIve','ReVIve','revive-runtime.exe','revive.exe','F4'))):
        larp=i%2; r,z=base('ow%d ^&(x)'%i,larp); d=r+r'\home\Games\it'; w(d+'\\'+exe); w(d+'\\'+starter); H=r+'\\la\\'+home+r'\mods'
        V=word=='vcrr'  # its own folder, once that's known: its Native engine reads no other
        for n,a in enumerate((word,H,d,d+'\\'+exe,d+'\\'+starter)):
            shutil.rmtree(r+'\\la\\'+home,ignore_errors=True); shutil.rmtree(d+r'\mods',ignore_errors=True); M=d+r'\mods' if V and n>1 else H; N=H if M!=H else d+r'\mods'
            rc,o=run(r,z,a,'/y'); out+=[(word+' given %d'%n,rc==0 and has(M+r'\Kerosene.asi') and has(M+r'\ViceHook.dll') and 'menu with '+key in o and not has(N) and (word=='kestrel')==('start-kestrel-classic.cmd' in o) and (V and n<2)==("Playing vcrr's Native" in o) or print(o))]
        A=d if V else word
        rc,o=run(r,z,'/list'); out+=[(word+' listed','KEROSENE-INSTALL|'+name+'|any|'+A+'|'+M+'|' in o and o.count('|'+name+'|')==1 or print(o))]
        rc,o=run(r,z,'/which',d); out+=[(word+' which','|'+name+'|any|'+A+'|'+M+'|' in o or print(o))]
        r,z=base('ox%d'%i,larp); w(r+'\\la\\'+home+(r'\launcher.toml' if word=='revive' else r'\data\x')); rc,o=run(r,z,'/y'); out+=[(word+' found by its folder',rc==0 and has(r+'\\la\\'+home+r'\mods\Kerosene.asi') or print(o))]
        r,z=base('oy%d ^&(x)'%i,1); d=r+r'\home\Games\it'; w(d+'\\'+exe); M=d+r'\mods'; w(M+r'\Kerosene.asi',b'OLD KEROSENE-VERSION:0.14.0-alpha:'); w(M+r'\ViceHook.dll'); rc,o=run(r,z,'/y')
        out+=[(word+' found by its program, and the copy it loads first is updated',rc==0 and has(r+'\\la\\'+home+r'\mods\Kerosene.asi')==(not V) and open(M+r'\Kerosene.asi','rb').read().startswith(b'NEW') or print(o))]
    r,z=base('oz',1); feed(r)
    for a in ('clancy','mandy'): run(r,z,a,'/y')
    for h in ('clancy','leonida'): aged(r+'\\la\\'+h+r'\mods')
    rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('update.bat',rc==0 and 'Updated clancy-larp' in o and 'Updated Mandy' in o or print(o))]
    r,z=base('oq',1); d=r+r'\home\larp'; w(d+r'\bin\larp.exe'); w(r+r'\la\clancy\x\y'); rc,o=run(r,z,inp='1A'); out+=[('larp and clancy-larp together',has(d+r'\bin\xinput1_4.dll') and has(d+r'\mods\Kerosene.asi') and has(r+r'\la\clancy\mods\Kerosene.asi') and not has(r+r'\la\clancy\bin') or print(o))]
    return out
@test
def own_moved():
    # Launchers that read another folder since: ReVIve (VictoryX\\mods until 2026-12-31), vcrr (its Native engine: only its own folder)
    out=[]; OLD=b'OLD KEROSENE-VERSION:0.14.5-alpha: [Kerosene] Despawn Previous'
    def was(m): w(m+r'\Kerosene.asi',OLD); w(m+r'\ViceHook.dll',b'OLDVH'); w(m+r'\ViceHook.ini','vh'); w(m+r'\Kerosene\settings.ini','mine')
    def new(m): return (rb(m+r'\Kerosene.asi') or b'').startswith(b'NEW') and rb(m+r'\ViceHook.dll')==b'NEWVH' and has(m+r'\Kerosene\version.txt')
    for n,mark in (('mva',()),('mvb',(r'\la\ReVIve\launcher.toml',))):
        r,z=base(n+' ^&(x)',1); feed(r); X=r+r'\la\VictoryX\mods'; R=r+r'\la\ReVIve\mods'; was(X)
        for f in mark: w(r+f)
        w(r+r'\la\Kerosene\installs.txt','ReVIve|any|revive|'+X+'\r\n')
        rc,o=run(r,z,'/list'); out+=[(n+' the old place is listed while the new one is empty','KEROSENE-INSTALL|ReVIve|any|revive|'+X+'|0.14.5-alpha' in o and o.count('|ReVIve|')==1 or print(o))]
        rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[(n+' updated in both, with the settings',rc==0 and 'Updated ReVIve' in o and new(R) and new(X) and rb(R+r'\Kerosene\settings.ini')==b'mine' and rb(R+r'\ViceHook.ini')==b'vh' and rb(X+r'\Kerosene\settings.ini')==b'mine' or print(o))]
        w(R+r'\Kerosene\settings.ini','newer'); rc,o=run(r,z,'revive','/y'); out+=[(n+' its own settings stay',rc==0 and rb(R+r'\Kerosene\settings.ini')==b'newer' and "are kept" not in o or print(o))]
        rc,o=run(r,z,'/list'); out+=[(n+' then the new place','|revive|'+R+'|' in o or print(o))]
    for n,f,both in (('mvc',r'\la\VictoryX\launcher.toml',1),('mvd',r'\la\ReVIve\state.json',0)):
        r,z=base(n,1); w(r+r'\la\VictoryX\game\x'); w(r+f); rc,o=run(r,z,'/y'); out+=[(n+' a new install, and the old place only while nothing says it is a newer one',rc==0 and new(r+r'\la\ReVIve\mods') and new(r+r'\la\VictoryX\mods')==bool(both) or print(o))]
    # the other ReVIve: said, and nothing is put anywhere
    for n,larp in (('mve',1),('mvf',0)):
        for a in ('',r'\ReVIve-Launcher.exe'):
            r,z=base(n+str(len(a)),larp); d=r+r'\home\far\it'; w(d+r'\ReVIve-Launcher.exe'); w(d+r'\target\release\victory.exe'); w(r+r'\la\ReVIve\data\x'); rc,o=run(r,z,d+a,'/y')
            out+=[(n+a+' the other ReVIve',rc==1 and o.count('by Jrjy3')==1 and not has(r+r'\la\ReVIve\mods') and not has(d+r'\mods') and not has(r+r'\la\VictoryX') or print(o))]
    # vcrr: the copy in AppData stays as new, its settings go along, and a folder far away is remembered
    r,z=base('mvg ^&(x)',1); feed(r); L=r+r'\la\vcrr\mods'; was(L); d=r+r'\home\Games\vcrr 1'; w(d+r'\bin\vcrr.exe'); w(d+r'\bin\vcrr-game.exe'); w(d+r'\vcrr-launcher.exe')
    rc,o=run(r,z,'/list'); out+=[('vcrr: what is there now is listed','|vcrr|any|'+d+'|'+L+'|0.14.5-alpha' in o and o.count('|vcrr|')==1 or print(o))]
    rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('vcrr updated in both',rc==0 and 'Updated vcrr' in o and new(L) and new(d+r'\mods') and rb(d+r'\mods\Kerosene\settings.ini')==b'mine' or print(o))]
    r,z=base('mvh',1); feed(r); d=r+r'\far away\vcrr'; w(d+r'\bin\vcrr.exe'); w(d+r'\vcrr-launcher.exe'); w(r+r'\la\vcrr\x'); rc,o=run(r,z,d+r'\vcrr-launcher.exe','/y')
    aged(d+r'\mods'); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('vcrr remembered',rc==0 and new(d+r'\mods') and not has(r+r'\la\vcrr\mods') or print(o))]
    return out
@test
def vodka_moved():
    # Tequila where Americas Launcher puts it, and a copy switched off in the launcher of Vodka's family
    out=[]; r,z=base('vma',1); d=r+r'\la\tequila-n'; w(d+r'\tequila.exe'); rc,o=run(r,z,'/y'); out+=[('tequila-n found',rc==0 and has(d+r'\mods\Kerosene.asi') and has(d+r'\xinput1_4.dll') or print(o))]
    for n,x,keys in (('vmb','vodka.exe','F5 to F10'),('vmc','vodka-continued.exe','F5 to F11'),('vmd','tequila.exe','F1, F3 and F5 to F12')):
        r,z=base(n,1); d=r+r'\home\it'; w(d+'\\'+x); M=d+r'\mods'; w(M+r'\Kerosene.asi.disabled',b'OFF'); w(M+r'\ViceHook.dll.disabled',b'OFFVH'); w(M+r'\other.asi.disabled'); rc,o=run(r,z,d,'/y')
        bk=[rb(os.path.join(p,f)) for p,_,fs in os.walk(d+r'\Kerosene-backup') for f in fs]; out+=[(n+' switched on again',rc==0 and has(M+r'\Kerosene.asi') and not has(M+r'\Kerosene.asi.disabled') and not has(M+r'\ViceHook.dll.disabled') and has(M+r'\other.asi.disabled') and {b'OFF',b'OFFVH'}<=set(bk) and keys in o or print(o,bk))]
    return out
@test
def coroq_portable():
    out=[]
    for n,sub_,portable in (('cqa',('Roaming',),1),('cqb ^&(x)',('Local',),1),('cqc',(),1),('cqd',('other',),0)):
        for larp in (0,1):
            r,z=base(n+str(larp),larp); d=r+r'\far\Coroq 1'; w(d+r'\Coroq.exe'); w(d+r'\native\coroq-engine.exe'); os.makedirs(d+r'\portable')
            for s in sub_: os.makedirs(d+r'\portable'+'\\'+s)
            cset(r,COROQ); before=rb(r+r'\ra\Coroq\settings'); S=d+r'\portable\Roaming\Coroq\settings'; M=(d+r'\portable\Local' if portable else r+r'\la')+r'\Coroq\kerosene'
            if sub_==('Roaming',): w(S,before)
            rc,o=run(r,z,d+(r'\Coroq.exe' if larp else ''),'/y')
            out+=[(n+' goes in the right place',rc==0 and has(M+r'\Kerosene.asi') and (rb(r+r'\ra\Coroq\settings')==before)==bool(portable) and has(r+r'\la\Coroq\kerosene')==(not portable) or print(o))]
            if sub_==('Roaming',): out+=[(n+' switched on',json.loads(rb(S).decode('utf-8'))['scriptHooks']==[M+r'\ViceHook.dll'] and 'Switched on in Coroq' in o or print(o))]
            elif portable: out+=[(n+' start it once first','ONE MORE STEP: start Coroq once' in o or print(o))]
            rc,o=run(r,z,'/list'); out+=[(n+' listed','KEROSENE-INSTALL|Coroq|any|'+(d if portable else 'coroq')+'|'+M+'|' in o or print(o))]
            rc,o=run(r,z,'/which',d); out+=[(n+' which','KEROSENE-INSTALL|Coroq|any|'+(d if portable else 'coroq')+'|'+M+'|' in o or print(o))]
            rc,o=run(r,z,'coroq','/y'); out+=[(n+' the word is the one in AppData',rc==0 and has(r+r'\la\Coroq\kerosene\Kerosene.asi') or print(o))]
    r,z=base('cqe',1); d=r+r'\far\Coroq'; w(d+r'\Coroq.exe'); w(d+r'\native\coroq-engine.exe'); w(d+r'\portable\Roaming\Coroq\settings',json.dumps(COROQ)); cset(r,COROQ); rc,o=run(r,z,d,'/y',COROQ_PORTABLE='0'); out+=[('switched off in Windows',rc==0 and not has(d+r'\portable\Local') and has(r+r'\la\Coroq\kerosene\Kerosene.asi') or print(o))]
    feed(r); run(r,z,d,'/y'); aged(d+r'\portable\Local\Coroq\kerosene'); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('updated',rc==0 and (rb(d+r'\portable\Local\Coroq\kerosene\Kerosene.asi') or b'').startswith(b'NEW') or print(o))]
    return out
@test
def any_other():
    out=[]; E=b'MZ..XINPUT1_4.dll..xgameruntime.dll..'
    for i,sub in enumerate(('','\\bin')):
        r,z=base('ao%d ^&(x)'%i,1); d=r+r'\home\far\Fork ^&(y)'; w(d+sub+r'\fork.exe',E); w(d+r'\launcher.exe',b'MZ xinput1_4.dll'); rc,o=run(r,z,d,'/y')
        out+=[('%d in'%i,rc==0 and has(d+r'\mods\Kerosene.asi') and open(d+sub+r'\xinput1_4.dll','rb').read()==b'LOADER' and 'the message at the start' in o or print(o))]
        rc,o=run(r,z,'/list'); out+=[('%d listed'%i,'KEROSENE-INSTALL|fork|larp|'+d+sub+'|'+d+r'\mods|' in o or print(o))]
        feed(r); aged(d+r'\mods'); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('%d updated'%i,rc==0 and 'Updated fork' in o and open(d+r'\mods\Kerosene.asi','rb').read().startswith(b'NEW') or print(o))]
    r,z=base('aen',1); d=r+r'\home\far\it'; w(d+r'\engine\fork.exe',E); w(d+r'\it.exe',b'MZ xinput1_4.dll'); rc,o=run(r,z,d,'/y'); out+=[('in an engine folder',rc==0 and has(d+r'\engine\xinput1_4.dll') and has(d+r'\engine\mods\Kerosene.asi') or print(o))]
    for n,b in (('a launcher window',b'MZ xinput1_4.dll'),('no xinput',b'MZ xgameruntime')):
        r,z=base('ap'+n[-3:],1); d=r+r'\home\far\it'; w(d+r'\it.exe',b); rc,o=run(r,z,d,'/y'); out+=[(n+': stops',rc==1 and not has(d+r'\mods') or print(o))]
    r,z=base('aq',1); d=r+r'\home\far\it'; w(d+r'\it.exe',E); w(d+r'\xinput1_4.dll',b'VISE'); w(d+r'\vise_core.dll'); rc,o=run(r,z,d,inp='N'); out+=[('another loader stays on No',open(d+r'\xinput1_4.dll','rb').read()==b'VISE' and not has(d+r'\mods') or print(o))]
    r,z=base('ar',0); d=r+r'\home\far\it'; w(d+r'\it.exe',E); rc,o=run(r,z,d,'/y'); out+=[('the other zip says so',rc==1 and 'larp.zip' in o and not has(d+r'\mods') or print(o))]
    r,z=base('as',1); w(r+r'\home\Desktop\it\it.exe',E); rc,o=run(r,z,'/y'); out+=[('never by itself',rc==1 or print(o))]
    return out
EHF=('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png',r'Kerosene\version.txt')
def ehook(d,x=b'MZ xinput1_4.dll xgameruntime.dll'): w(d+r'\enginehook.exe',x); w(d+r'\data\enginehook.toml')
@test
def enginehook_all():
    # 0.15.7: mods beside enginehook.exe, from both zips, with no loader (its program would pass for "any other launcher")
    out=[]
    for larp in (0,1):
        for n,arg in (('ea',''),('eb ^&(q)!',r'\enginehook.exe'),('ec','\\'),('ed',r'\mods'),('ee',r'\data'),('ef',r'\data\mods')):
            r,z=base(n+str(larp),larp); d=r+r'\home\far\Engine Hook ^&(1)'; ehook(d); os.makedirs(d+r'\data\mods')
            if arg==r'\mods': os.makedirs(d+arg)
            rc,o=run(r,z,d+arg,'/y'); out+=[(n+' %d in'%larp,rc==0 and all(has(d+'\\mods\\'+f) for f in EHF) and not has(d+r'\xinput1_4.dll') and not os.listdir(d+r'\data\mods') or print(o)),(n+' %d says'%larp,'menu with F4 (EngineHook keeps F6 to F12' in o and 'Its Mods page turns' in o and 'ONE MORE' not in o and ' is installed.' in o or print(o))]
            rc,o=run(r,z,'/list'); out+=[(n+' %d listed'%larp,o.count('KEROSENE-INSTALL|')==1 and 'KEROSENE-INSTALL|EngineHook|any|'+d+'|'+d+r'\mods|' in o or print(o))]
            rc,o=run(r,z,'/which',d+arg); out+=[(n+' %d which'%larp,'KEROSENE-INSTALL|EngineHook|any|'+d+'|'+d+r'\mods|' in o or print(o))]
        # found by itself, from the list, by the folder asked for, and where it was before
        r,z=base('eg%d'%larp,larp); d=r+r'\home\Desktop\launchers\EH'; ehook(d); rc,o=run(r,z,'/y'); out+=[('%d found by itself'%larp,rc==0 and has(d+r'\mods\Kerosene.asi') or print(o))]
        r,z=base('eh%d'%larp,larp); d=r+r'\home\Desktop\EH'; ehook(d); cset(r,COROQ); rc,o=run(r,z,inp='1A'); out+=[('%d with Coroq from the list'%larp,'EngineHook: "'+d in o and has(d+r'\mods\Kerosene.asi') and has(r+r'\la\Coroq\kerosene\Kerosene.asi') or print(o))]
        r,z=base('ei%d'%larp,larp); d=r+r'\far away\EH'; ehook(d); rc,o=run(r,z,inp='2'+d+'\r\n'); out+=[('%d pasted'%larp,'enginehook.exe' in o and has(d+r'\mods\Kerosene.asi') or print(o))]
        rc,o=run(r,z,'/y'); out+=[('%d remembered'%larp,rc==0 and d in o or print(o))]
    r,z=base('ej',0); d=r+r'\home\Desktop\EH'; ehook(d); os.makedirs(r+r'\la\victory'); rc,o=run(r,z,'/y'); out+=[('/y keeps to VIctory',has(r+r'\la\victory\mods\Kerosene.asi') and not has(d+r'\mods') or print(o))]
    return out
@test
def enginehook_more():
    out=[]; old=b'MZ\0\0'+'ProductName\0ViceHook\0'.encode('utf-16-le')
    for larp in (0,1):
        # what was there: switched off on its Mods page, a copy in data\\mods, our loader, settings, another mod
        r,z=base('ek%d'%larp,larp); d=r+r'\home\EH'; ehook(d); M=d+r'\mods'; D=d+r'\data\mods'
        for f in (r'\Kerosene.asi.disabled',r'\ViceHook.dll.disabled',r'\theirs.asi.disabled',r'\theirs.asi'): w(M+f)
        w(M+r'\Kerosene\settings.ini','mine'); w(D+r'\Kerosene.asi'); w(D+r'\ViceHook.dll'); w(D+r'\their mod\mod.toml'); w(d+r'\xinput1_4.dll',old); rc,o=run(r,z,d,'/y')
        out+=[('%d on again'%larp,rc==0 and has(M+r'\Kerosene.asi') and not has(M+r'\Kerosene.asi.disabled') and not has(M+r'\ViceHook.dll.disabled') and has(M+r'\theirs.asi.disabled') and has(M+r'\theirs.asi') or print(o)),
              ('%d data mods'%larp,os.listdir(D)==['their mod'] or print(o)),('%d loader out'%larp,not has(d+r'\xinput1_4.dll') and 'loader beside enginehook.exe' in o or print(o)),('%d settings'%larp,open(M+r'\Kerosene\settings.ini').read()=='mine')]
        r,z=base('el%d'%larp,larp); d=r+r'\home\EH'; ehook(d); w(d+r'\xinput1_4.dll',b'MZ VISE'); rc,o=run(r,z,d,'/y'); out+=[("%d another mod's loader stays"%larp,rc==0 and has(d+r'\xinput1_4.dll') or print(o))]
        # mods held off after a game that ended badly: said, and its mark left alone
        for n,e in (('em',{}),('en',{'ENGINEHOOK_HOME':'x'})):
            r,z=base(n+str(larp),larp); d=r+r'\home\EH'; ehook(d); H=d+r'\data'
            if e: H=r+r'\its data'; e={'ENGINEHOOK_HOME':H}
            w(H+r'\mods\.enginehook\held-off',b''); rc,o=run(r,z,d,'/y',**e); out+=[(n+' %d held off'%larp,rc==0 and 'ONE MORE STEP: EngineHook keeps all mods off now' in o and 'Not finished yet' in o and has(H+r'\mods\.enginehook\held-off') or print(o))]
    # another launcher in the same folder: the folder is that one's, enginehook.exe named is this one
    r,z=base('eo',1); d=r+r'\home\both'; ehook(d); w(d+r'\vodka.exe'); rc,o=run(r,z,d,'/y'); out+=[('Vodka beside it is meant',rc==0 and has(d+r'\xinput1_4.dll') and 'Vodka' in o or print(o))]
    r,z=base('ep',1); d=r+r'\home\both'; ehook(d); w(d+r'\vodka.exe'); rc,o=run(r,z,d+r'\enginehook.exe','/y'); out+=[('its program named',rc==0 and has(d+r'\mods\Kerosene.asi') and not has(d+r'\xinput1_4.dll') or print(o))]
    r,z=base('eq',0); d=r+r'\home\both'; ehook(d); w(d+r'\darner.exe'); rc,o=run(r,z,d,'/y'); out+=[('darner beside it is meant',rc==0 and has(r+r'\la\darner\mods\Kerosene.asi') and not has(d+r'\mods') or print(o))]
    rc,o=run(r,z,d+r'\enginehook.exe','/y'); out+=[('its program named, darner beside it',rc==0 and has(d+r'\mods\Kerosene.asi') or print(o)),('and both are listed',run(r,z,'/list')[1].count('KEROSENE-INSTALL|')==2)]
    r,z=base('er',1); feed(r); d=r+r'\home\EH'; ehook(d); run(r,z,d,'/y'); M=d+r'\mods'; w(M+r'\Kerosene\settings.ini','mine'); aged(M); rc,o=update(r,r+r'\feed\p1\update.bat','/y')
    out+=[('update.bat',rc==0 and 'Updated EngineHook' in o and 'menu F4' in o and open(M+r'\Kerosene.asi','rb').read().startswith(b'NEW') and open(M+r'\Kerosene\settings.ini').read()=='mine' or print(o))]
    aged(M); w(d+r'\data\mods\.enginehook\held-off'); rc,o=update(r,r+r'\feed\p1\update.bat','/y'); out+=[('update.bat says mods are off',rc==0 and 'Not finished yet' in o or print(o))]
    return out
@test
def enginehook_running():
    # The launcher and the game are the same program: only "enginehook.exe play" stops an install. A copy of cmd.exe stands in.
    out=[]
    for n,args,stops in (('ga','play /d /k',True),('gb','play --no-mods /d /k',True),('gc','/d /k',False),('gd','prepare play /d /k',False)):
        r,z=base(n,1); feed(r); d=r+r'\home\EH (1)'; ehook(d,open(r'C:\Windows\System32\cmd.exe','rb').read()); e=env(r)
        p=subprocess.Popen('"'+d+'\\enginehook.exe" '+args,env=e,stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            rc,o=run(r,z,d,'/y',KEROSENE_TEST_CLOSED=''); out+=[(n+(' stops' if stops else ' goes on'),(rc==1 and "EngineHook's game is running" in o and 'own\r\n  window' not in o and not has(d+r'\mods') if stops else rc==0 and has(d+r'\mods\Kerosene.asi')) or print(o))]
            r2,z2=base(n+'x',1); d2=r2+r'\home\EH'; ehook(d2); rc,o=run(r2,z2,d2,'/y',KEROSENE_TEST_CLOSED=''); out+=[(n+' another copy of EngineHook is free',rc==0 and has(d2+r'\mods\Kerosene.asi') or print(o))]
            if stops: aged(d+r'\mods'); rc,o=update(r,r+r'\feed\p1\update.bat','/y',procs='enginehook-play'); out+=[(n+' update.bat stops',rc==1 and "EngineHook's game is running" in o and open(d+r'\mods\Kerosene.asi','rb').read().startswith(b'OLD') or print(o))]
        finally: p.kill(); p.wait()
    return out
# ---- CNF 2.0 (0.15.7): bin\cnf.exe loads no mods itself, but it does load xinput1_4.dll: laid out like larp -------------
CNFB=b'MZ xgameruntime.dll XINPUT1_4.dll'
def cnf(d,b=CNFB):
    w(d+r'\bin\cnf.exe',b); w(d+r'\bin\SDL3.dll',b'THEIRS'); w(d+r'\launch.cmd'); w(d+r'\configure.cmd'); w(d+r'\README.txt'); os.makedirs(d+r'\logs',exist_ok=True)
def rb(p): return open(p,'rb').read() if has(p) else None
@test
def cnf_all():
    out=[]
    for n,arg in (('cnf-na',''),('cnf-nb ^&(q)!',r'\bin\cnf.exe'),('cnf-nc','\\'),('cnf-nd',r'\launch.cmd'),('cnf-ne',r'\bin'),('cnf-nf',r'\mods'),('cnf-ng',r'\configure.cmd')):
        r,z=base(n,1); w(z+r'\sdl3\SDL3.dll',b'OURS'); d=r+r'\home\far\CNF 2 ^&(1)'; cnf(d); M=d+r'\mods'
        if arg==r'\mods': os.makedirs(M)
        rc,o=run(r,z,d+arg,'/y')
        out+=[(n+' in',rc==0 and all(has(M+'\\'+f) for f in ('Kerosene.asi','ViceHook.dll',r'Kerosene\banner.png',r'Kerosene\version.txt')) and rb(d+r'\bin\xinput1_4.dll')==b'LOADER' and not has(d+r'\bin\mods') or print(o)),
              (n+' its SDL3 stays',rb(d+r'\bin\SDL3.dll')==b'THEIRS'),(n+' says','menu with F7 (CNF keeps F10 and F11' in o and "isn't a launcher" not in o and ' is installed.' in o or print(o)),
              (n+' noted',rb(r+r'\la\Kerosene\installs.txt').decode('utf-8').strip()=='CNF|larp|'+d+'|'+M or print(o))]
        rc,o=run(r,z,'/list'); out+=[(n+' listed',o.count('KEROSENE-INSTALL|')==1 and 'KEROSENE-INSTALL|CNF|larp|'+d+'|'+M+'|' in o or print(o))]
        rc,o=run(r,z,'/which',d+arg); out+=[(n+' which','KEROSENE-INSTALL|CNF|larp|'+d+'|'+M+'|' in o or print(o))]
    # found by itself, from the list beside another one, by the folder asked for, and where it was before
    r,z=base('cnf-nh',1); d=r+r'\home\Desktop\launchers\cnf-ee424ca0e9'; cnf(d); rc,o=run(r,z,'/y'); out+=[('found by itself',rc==0 and 'Found CNF:' in o and has(d+r'\mods\Kerosene.asi') or print(o))]
    r,z=base('cnf-ni',1); d=r+r'\home\Desktop\CNF'; cnf(d); L=r+r'\home\Desktop\larp'; w(L+r'\bin\larp.exe'); rc,o=run(r,z,inp='1A'); out+=[('with the older CNF from the list','CNF: "'+d in o and 'larp: "'+L in o and has(d+r'\bin\xinput1_4.dll') and has(L+r'\bin\xinput1_4.dll') and 'menu with F4' in o and 'menu with F7' in o or print(o))]
    r,z=base('cnf-nj',1); d=r+r'\far away\CNF'; cnf(d); rc,o=run(r,z,inp='2"'+d+'\\launch.cmd"\r\n'); out+=[('dragged in','CNF 2.0' in o and has(d+r'\mods\Kerosene.asi') or print(o))]
    rc,o=run(r,z,'/y'); out+=[('remembered',rc==0 and d in o or print(o))]
    r,z=base('cnf-nn',1); d=r+r'\la\cnf'; w(d+r'\game.txt','C:\\x.exe'); rc,o=run(r,z,'/y'); out+=[('its settings folder alone is nothing',rc==1 and not has(d+r'\mods') or print(o))]
    cnf(d); rc,o=run(r,z,'/y'); out+=[('from Americas Launcher',rc==0 and 'Found CNF:' in o and has(d+r'\mods\Kerosene.asi') and rb(d+r'\bin\xinput1_4.dll')==b'LOADER' or print(o))]
    r,z=base('cnf-no',1); d=r+r'\home\far\cnf'; cnf(d,b'MZ'); w(d+r'\series-x.cmd')
    for a in ('',r'\bin\cnf.exe'): rc,o=run(r,z,d+a,'/y'); out+=[('another cnf'+a,rc==1 and not has(d+r'\mods') and not has(d+r'\bin\xinput1_4.dll') or print(o))]
    rc,o=run(r,z,'/y'); out+=[('nor by itself',rc==1 and not has(d+r'\mods') or print(o))]
    # the zip extracted into CNF's folder
    r,z=base('cnf-nk',1); d=r+r'\far\CNF'; cnf(d); shutil.copytree(z,d,dirs_exist_ok=True); rc,o=run(r,d,'/y'); out+=[('extracted into it',rc==0 and "CNF's folder" in o and rb(d+r'\bin\xinput1_4.dll')==b'LOADER' and has(d+r'\mods\Kerosene\version.txt') or print(o))]
    r,z=base('cnf-nl',1); d=r+r'\far\CNF'; cnf(d); z2=d+r'\Kerosene-larp'; shutil.copytree(z,z2); rc,o=run(r,z2,'/y'); out+=[('extracted into a folder in it',rc==0 and has(d+r'\mods\Kerosene.asi') or print(o))]
    # the other zip
    for a in ('',r'\bin\cnf.exe',r'\launch.cmd'):
        r,z=base('cnf-nm%d'%len(a),0); d=r+r'\home\CNF'; cnf(d); rc,o=run(r,z,d+a,'/y'); out+=[('other zip says so '+a,rc==1 and '-larp.zip: extract it' in o and not has(d+r'\mods') or print(o))]
    return out
@test
def cnf_mods():
    out=[]; old=b'MZ\0\0'+'ProductName\0ViceHook\0'.encode('utf-16-le')
    # which mods folder: the one above bin, unless Kerosene, or the only mods folder, is in bin
    for n,have,want in (('oa',(r'mods\other.asi',),'mods'),('ob',(r'bin\mods\other.asi',),r'bin\mods'),('oc',(r'mods\other.asi',r'bin\mods\other.asi'),'mods'),('od',(r'mods\other.asi',r'bin\mods\ViceHook.dll'),r'bin\mods'),('oe',(r'mods\ViceHook.dll',r'bin\mods\ViceHook.dll'),'mods')):
        r,z=base(n,1); d=r+r'\home\CNF'; cnf(d)
        for f in have: w(d+'\\'+f)
        rc,o=run(r,z,d,'/y'); other='mods' if want!='mods' else r'bin\mods'
        out+=[(n+' '+want,rc==0 and has(d+'\\'+want+r'\Kerosene.asi') and not has(d+'\\'+other+r'\Kerosene.asi') and all(has(d+'\\'+f) for f in have) or print(o)),(n+' listed',d+'\\'+want+'|' in run(r,z,'/list')[1]),(n+' which',d+'\\'+want+'|' in run(r,z,'/which',d)[1])]
    # cnf.exe in a folder that isn't called bin: mods beside it, or above it when ViceHook is there (the loader starts that one)
    r,z=base('of',1); d=r+r'\home\far\flat'; w(d+r'\cnf.exe',CNFB); rc,o=run(r,z,d,'/y'); out+=[('flat',rc==0 and has(d+r'\mods\Kerosene.asi') and has(d+r'\xinput1_4.dll') or print(o)),('flat listed','|'+d+'|'+d+r'\mods|' in run(r,z,'/list')[1])]
    r,z=base('og',1); d=r+r'\home\far\flat'; w(d+r'\cnf.exe',CNFB); w(r+r'\home\far\mods\ViceHook.dll'); rc,o=run(r,z,d+r'\cnf.exe','/y'); out+=[('flat, mods above',rc==0 and has(r+r'\home\far\mods\Kerosene.asi') and not has(d+r'\mods') or print(o))]
    # Kerosene put where nothing loads it; settings; the old files in the backup
    r,z=base('oh',1); d=r+r'\home\CNF'; cnf(d); M=d+r'\mods'; w(M+r'\Kerosene.asi',b'OLD'); w(M+r'\ViceHook.dll',b'OLDVH'); w(M+r'\Kerosene\settings.ini','mine'); w(d+r'\bin\Kerosene.asi'); w(d+r'\ViceHook.dll'); w(d+r'\bin\xinput1_4.dll',b'OLDLOADER'); rc,o=run(r,z,d,'/y')
    bk=[os.path.join(p,f) for p,_,fs in os.walk(d+r'\Kerosene-backup') for f in fs]
    out+=[('over an older one',rc==0 and rb(d+r'\bin\xinput1_4.dll')==b'LOADER' and rb(M+r'\Kerosene.asi').startswith(b'NEW') and rb(M+r'\Kerosene\settings.ini')==b'mine' and not has(d+r'\bin\Kerosene.asi') and not has(d+r'\ViceHook.dll') or print(o)),
          ('backup',{b'OLD',b'OLDVH',b'OLDLOADER'}<={rb(f) for f in bk} or print(o,bk))]
    # another mod's file where the loader goes: asked first, and saved
    r,z=base('oi',1); d=r+r'\home\CNF'; cnf(d); w(d+r'\bin\xinput1_4.dll',b'VISE'); w(d+r'\bin\vise_core.dll'); rc,o=run(r,z,inp='1YN'); out+=[('no: nothing changes',"isn't ViceHook's loader" in o and "VISE's" in o and rb(d+r'\bin\xinput1_4.dll')==b'VISE' and not has(d+r'\mods') or print(o))]
    rc,o=run(r,z,inp='1YY'); out+=[('yes: saved',rb(d+r'\bin\xinput1_4.dll')==b'LOADER' and any(rb(os.path.join(p,f))==b'VISE' for p,_,fs in os.walk(d+r'\Kerosene-backup') for f in fs) or print(o))]
    # another launcher in the same folder is the one meant, cnf.exe named is this one
    r,z=base('oj',1); d=r+r'\home\both'; cnf(d); w(d+r'\bin\larp.exe'); rc,o=run(r,z,d,'/y'); out+=[('larp beside it is meant',rc==0 and 'menu with F4' in o or print(o))]
    rc,o=run(r,z,d+r'\bin\cnf.exe','/y'); out+=[('its program named',rc==0 and 'menu with F7' in o or print(o))]
    r,z=base('ok',0); d=r+r'\home\both'; cnf(d); w(d+r'\darner.exe'); rc,o=run(r,z,d,'/y'); out+=[('darner beside it is meant',rc==0 and has(r+r'\la\darner\mods\Kerosene.asi') and not has(d+r'\mods') or print(o))]
    return out
@test
def cnf_update():
    out=[]
    # installed by this version, and as 0.15.5 and 0.15.6 noted it ("any other launcher", with its bin folder)
    for n,row in (('pa',None),('pb','cnf|larp|%s\\bin|%s\\mods')):
        r,z=base(n,1); feed(r); d=r+r'\far\CNF (1)'; cnf(d); M=d+r'\mods'; run(r,z,d,'/y'); w(M+r'\Kerosene\settings.ini','mine')
        if row: w(r+r'\la\Kerosene\installs.txt',row%(d,d)+'\r\n')
        aged(M); w(d+r'\bin\xinput1_4.dll',b'OLDLOADER'); rc,o=run(r,z,'/list'); out+=[(n+' listed once',o.count('KEROSENE-INSTALL|')==1 and 'KEROSENE-INSTALL|CNF|larp|'+d+'|'+M+'|' in o or print(o))]
        rc,o=update(r,r+r'\feed\p1\update.bat','/y')
        out+=[(n+' updated',rc==0 and 'Updated CNF' in o and 'menu F7' in o and rb(M+r'\Kerosene.asi').startswith(b'NEW') and rb(M+r'\Kerosene\settings.ini')==b'mine' and rb(d+r'\bin\xinput1_4.dll')!=b'OLDLOADER' or print(o)),
              (n+' noted once',rb(r+r'\la\Kerosene\installs.txt').decode('utf-8').strip()=='CNF|larp|'+d+'|'+M)]
    # the game running: a copy of cmd.exe stands in for cnf.exe
    r,z=base('pc',1); feed(r); d=r+r'\home\CNF'; cnf(d,open(r'C:\Windows\System32\cmd.exe','rb').read()); p=subprocess.Popen('"'+d+'\\bin\\cnf.exe" /d /k',env=env(r),stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        rc,o=run(r,z,d,'/y',KEROSENE_TEST_CLOSED=''); out+=[('running: stops',rc==1 and 'cnf.exe is running' in o and not has(d+r'\mods') and not has(d+r'\bin\xinput1_4.dll') or print(o))]
        # Its window open is enough to find it, wherever it is. The search through this PC's folders is left out here.
        b=rb(z+r'\install.bat'); assert b.count(b'\r\n:larp_scan\r\n')==1; w(z+r'\install.bat',b.replace(b'\r\n:larp_scan\r\n',b'\r\n:larp_scan\r\nexit /b 0\r\n'))
        rc,o=run(r,z,inp='1Q',KEROSENE_LARP_SEARCH=''); out+=[('found by its window',d in o and 'CNF' in o[o.index('Looking for'):].split('\n',1)[1] or print(o))]
        M=d+r'\mods'; w(M+r'\Kerosene.asi'); aged(M); w(r+r'\la\Kerosene\installs.txt','CNF|larp|'+d+'|'+M+'\r\n'); rc,o=update(r,r+r'\feed\p1\update.bat','/y',procs='cnf.exe'); out+=[('update.bat stops',rc==1 and 'cnf.exe is running' in o and rb(M+r'\Kerosene.asi').startswith(b'OLD') or print(o))]
    finally: p.kill(); p.wait()
    return out
if len(sys.argv)>1: T=[f for f in T if _re.search(sys.argv[1],f.__name__)]
F=0;P=0
with cf.ThreadPoolExecutor(8) as ex:
    for f,x in zip(T,ex.map(lambda f:f(),T)):
        for n,ok in x: P+=bool(ok); F+=not ok; ok or print('FAIL',f.__name__,n)
print(P,'passed',F,'failed')
if not F: shutil.rmtree(B,ignore_errors=True)
sys.exit(1 if F else 0)
