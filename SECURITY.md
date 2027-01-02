# Security

Kerosene runs inside your game, downloads things, and can install addons other people made. This page says how to report a security problem, what protects you, and what nothing protects you from.

**Found a security hole?** Report it privately: **[Report a vulnerability](https://github.com/ACDevkit/Kerosene/security/advisories/new)**. Please don't open an issue for it.

| | |
|---|---|
| A way to harm Kerosene's users | [Report it privately](#report-a-security-problem) |
| A bad addon or theme on the Workshop | The **Report** button on its page. If it's harming people right now, [report it privately](#report-a-security-problem) too |
| You think you ran something bad | [What to do now](#if-you-ran-something-bad) |
| Your antivirus warns about Kerosene | [Check your download](#check-your-download) first, then [Support](https://kerosene.gg/support/) |
| A crash, or something that doesn't work | A normal [bug report](https://github.com/ACDevkit/Kerosene/issues/new/choose) |

## Report a security problem

1. Open **[Report a vulnerability](https://github.com/ACDevkit/Kerosene/security/advisories/new)** on GitHub. Only you and Kerosene's maintainers can read it.
2. No GitHub account? Ask on [Discord](https://discord.gg/sDN7XhsYy7) for someone from the team to message you privately. Don't write the details in a public channel.

**What helps us most:**

- What someone could do with it, and what they need first (a file on your PC, a Workshop account, your network, ...)
- The steps to make it happen, or a small harmless example
- Your versions: Kerosene, ViceHook, your launcher, and Windows or Linux
- Whether anyone else knows, or is already using it

**Please don't attach real malware.** Send its SHA-256 and where you found it, and we'll ask for more if we need it. Look through a `ViceHook.log` or a diagnostic log before you send it: they name folders on your PC, which often have your Windows user name in them.

### What happens then

1. We read it, try it ourselves and tell you what we found. Kerosene is made in our free time, so we can't promise an hour or a day, but security comes before everything else.
2. We fix it in private and keep you up to date. You're welcome to check the fix.
3. The fix goes out in a new release. If a file on the Workshop is the problem, we can act without one: it can be taken down at once, and games that use the Workshop or the list of known bad files act on it when they next ask kerosene.gg.
4. We publish what it was, who was affected and what to do, with your name in it if you like.

**Please keep it private until the fix is out.** If 90 days pass without one, you're free to publish it: tell us first, so we can warn people.

There's no reward money: Kerosene is free, and so is the work on it. You do get our thanks and a place in the [credits](docs/CREDITS.md).

### Testing it yourself

Go ahead and take Kerosene apart on your own PC: the code is here for that. On kerosene.gg and the Workshop, please:

- use only your own account and your own uploads
- stop as soon as you have shown the problem, and don't open, change or keep other people's data
- don't upload anything harmful, and don't flood the site with requests

If you stick to that and report what you find, you're helping us, and we'll treat you that way.

## What we look at

**Ours:** the menu (`Kerosene.asi`), `install.bat`, `update.bat`, `install.sh` and `update.sh`, the Workshop and kerosene.gg, the [Kerosene Installer](https://github.com/ACDevkit/Kerosene-Installer), and how releases are built and signed.

**We especially want to know about:**

- A theme, catalog, picture or other file that isn't meant to be a program, but runs code
- A way around the signature or SHA-256 checks, or to bring back an old list
- A file written, replaced or moved outside the folders Kerosene uses
- Someone getting into the Workshop's server, another person's account or the signing of releases
- An update that installs something we didn't release
- A way to make **Block Known Bad Files** move files it shouldn't
- Anything private that Kerosene sends or saves and this page doesn't mention

**Not a security problem in Kerosene:**

- **An addon or plugin that does harm once you installed it.** They are programs and can do what programs can ([more](#what-nothing-protects-you-from)). Report the addon itself.
- **A bad file that Block Known Bad Files doesn't know yet.** Tell us about the file, so it can go on the list.
- **Something that needs full access to your PC already**, such as swapping files in your mods folder.
- **ViceHook, your launcher or the game.** They have their own teams. ViceHook takes [private reports](https://github.com/0x000NULL/vicehook/security/advisories/new) too. Not sure whose it is? Send it to us.

## Which versions get fixes

| Version | Security fixes |
|---|---|
| The [newest release](https://github.com/ACDevkit/Kerosene/releases/latest) | Yes |
| Anything older | No: update to the newest one |

A fix always comes as a new release. The menu tells you at the start when there is one, and `update.bat` (Linux: `bash update.sh`) installs it and keeps your settings. Use the `ViceHook.dll` that comes in the same zip.

## Get the real Kerosene

Kerosene is free. There's no paid version, and you never sign in to download it. The real files are only here:

- [kerosene.gg](https://kerosene.gg/download/)
- GitHub: [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene/releases) and [ACDevkit/Kerosene-Installer](https://github.com/ACDevkit/Kerosene-Installer/releases)
- our mirror, [git.kerosene.gg](https://git.kerosene.gg/ACDevKit/Kerosene)

**Be careful with "fixes" in comments.** Scammers answer GitHub issues with a zip, or a command to paste into PowerShell. Much of that is removed automatically, but not always at once. Don't run it, whoever it says it's from.

### Check your download

**1. The signature.** Since 0.15.0, `Kerosene.asi` is signed, and so are `ViceHook.dll` and `xinput1_4.dll` in our zips. In PowerShell, in the folder you extracted:

```powershell
Get-AuthenticodeSignature .\mods\Kerosene.asi | Format-List Status, SignerCertificate
```

The status has to be **Valid** and the name **Ethan Aldrich**, who owns the certificate that signs ViceHook and Kerosene. `SDL3.dll` in `larp.zip` isn't signed: its makers don't sign it, and we only ship the exact file they released.

**2. The SHA-256**, a file's fingerprint. Every release has a list of them, in the file that ends in `SHA256SUMS.txt`:

```powershell
Get-FileHash .\Kerosene-*.zip
```

The long number has to be the same as in that release's list. Capitals don't matter.

**3. Where it was built** (for developers, with the [GitHub CLI](https://cli.github.com)). `Kerosene.asi` is built from this public code and signed by a [public workflow](https://github.com/0x000NULL/kerosene-signing), not on somebody's PC:

```powershell
gh attestation verify .\mods\Kerosene.asi -R 0x000NULL/kerosene-signing
```

These checks tell you that it's the file we released. They don't tell you that a file has no mistakes in it. If one of them fails, delete the file and download it again from the places above.

**Antivirus.** A mod menu reads your keys and changes a game's memory, so an antivirus sometimes takes it for something bad. Leave your antivirus on, and allow the file only after the checks above. Got it from somewhere else, or the checks fail? Then believe your antivirus.

## What Kerosene does on your PC

- **It changes the game's memory.** That's how a menu works. Some changes can end up in your save.
- **It runs as you.** The installer files don't ask for administrator rights, and Kerosene doesn't need them. Don't start your launcher as administrator: every mod in it would get those rights too.
- **It keeps its files together**, in the `Kerosene` folder inside your mods folder. Addons from the Workshop go into the mods folder. `ViceHook.log` is next to them, and the diagnostic log goes to your Desktop, only when you export it. The installer files keep what they replace in a `Kerosene-backup` folder, and the list of places you installed to in `%LOCALAPPDATA%\Kerosene` (Linux: `~/.local/share/Kerosene`).
- **It starts no other programs.** The one thing it opens is a folder in Explorer, when you ask for it in Theme Studio.
- **It doesn't write to the Windows registry.** On Linux under Gamescope it sets one Wine option (`UseTakeFocus`), so that the menu gets your keys.
- **It's for story mode only.** Don't use it online.

### What it connects to

| What | Where | When | Switch it off |
|---|---|---|---|
| Is there a newer version? | git.kerosene.gg, then GitHub | Once at each start | **Settings > Advanced > Check for Updates** |
| The [list of known bad files](#known-bad-files) (0.15.7) | kerosene.gg | At the start, then every 3 hours | **Settings > Advanced > Block Known Bad Files** |
| The Workshop: its list, pictures and files | kerosene.gg | Only after you turned the Workshop on | **Settings > Advanced > Workshop** |
| `update.bat`, `update.sh` | GitHub, then git.kerosene.gg | When you run them | |
| `install.bat`, `install.sh` | Nothing | | |

**Nothing about you is sent:** no account, no ID, no list of your files or mods, no statistics. A request from the menu says "Kerosene", its version and what it's for, and a download says which file it wants. As with any website, the server sees the internet address it came from. All of it goes over HTTPS, and Kerosene works without internet.

An addon can connect to other places. On the Workshop, its page has to say so. What the website keeps if you make an account is on its [privacy page](https://kerosene.gg/workshop/privacy/).

## How you're protected

| Risk | What stops it |
|---|---|
| **A changed update** | `update.bat` and `update.sh` check every download against the release's SHA-256 list and install nothing if it doesn't match. They never put an older version over a newer one |
| **A changed Workshop file** | Its SHA-256 and size are in the Workshop's list, and are checked before it's installed |
| **A changed Workshop list** | It's signed (Ed25519), and Kerosene has the public key built in: it refuses a list that was changed or signed by someone else |
| **An old list, to hide that something was taken down** | Every list has a number, and Kerosene refuses one older than it has seen |
| **A Workshop item that writes where it shouldn't** | Only plain file names in set folders. It can't replace Kerosene, ViceHook, a system file's name or a file something else put there |
| **A bad theme** | A theme is settings, pictures, fonts and sounds. It can't run anything |
| **A bad addon on the Workshop** | Every file is scanned for malware, and scanned again later. The team looks at the first version, and at each new one that can do something outside the game. Addons have to show their source code |
| **An addon that turns out bad later** | It's taken down, and Kerosene switches it off when it next gets the Workshop's list. Confirmed malware can go on the list of known bad files |
| **Updates you didn't ask for** | New versions of addons aren't installed by themselves unless you switch that on. Themes are, once the Workshop is on, and you can switch that off |
| **A release somebody tampered with** | `Kerosene.asi` is built from the public code and signed in a [public workflow](https://github.com/0x000NULL/kerosene-signing), not on our own PCs. A zip with an unsigned program in it isn't published (except for SDL's own file, which is known by its SHA-256) |

The details, for developers: [docs/WORKSHOP.md](docs/WORKSHOP.md#how-it-stays-safe) and [docs/DEVELOPING.md](docs/DEVELOPING.md#signing-0150).

### Known bad files

Since 0.15.7, Kerosene gets a signed list of files that are known to be bad. It compares the `.asi`, `.dll` and `.exe` files in your mods folder with it, on your PC, and moves a match to `Kerosene\quarantine\`. That includes files you put there yourself. Nothing is deleted, and **Settings > Advanced > Blocked Files** shows what was moved and why.

**It isn't a virus scanner.** It knows a file by its exact content, so it doesn't find:

- a bad file nobody has reported yet, or a known one with a single byte changed
- scripts for other loaders (Lua, JavaScript, .NET), or anything outside the mods folder

A bad file that's already there when the game starts **has run once** by the time it's moved, because ViceHook loads it before Kerosene. Moving it doesn't undo what it did. Everything about it: [docs/WORKSHOP.md](docs/WORKSHOP.md#known-bad-files).

## What nothing protects you from

**An addon or plugin is a program.** It runs inside the game with the same rights as you: it can read your files, go online and start other programs. Kerosene switches off an addon that keeps crashing, but it can't stop one that wants to do harm. That's true of every `.asi` and `.dll` in your mods folder, whichever menu or loader you use.

No scan and no check by a person finds everything, ours included. So:

- **Install only what you trust**, from a maker you can look up. Fewer mods is safer.
- **Prefer addons with public source code**, and download them from their own page or the Workshop.
- **Be suspicious of** a zip with a password, a mod that wants your antivirus off, one that wants administrator rights, and "free" versions of paid mods.
- **Keep everything up to date**, and keep copies of saves you care about.

The checks have limits too. The SHA-256 list is on the same release page as the zip, so it finds a damaged or changed download, but not somebody who took over that page. For that there's [the signature](#check-your-download), which `update.bat` doesn't check for you. And the key that signs the Workshop's lists is a secret on its server: someone who took over that server could sign a list too. That's why a hole there is one of the first things we want to hear about.

## If you ran something bad

If Kerosene showed you its malware warning, or you think a mod did something it shouldn't:

1. **Close the game.** Code that's already running stays until you do.
2. **Disconnect from the internet** if you think it's still doing something.
3. **Run a full scan** with Windows Security (**Virus & threat protection > Scan options > Full scan**), then the **Microsoft Defender Antivirus (offline scan)** from the same list.
4. **From another device**, change your passwords, your email's first. Sign out everywhere, and turn on two-step sign-in. Bad mods often steal sign-ins that are saved in the browser, and those can work without your password.
5. **Remove the file**, and everything else you got from the same place.
6. **Tell us**, so others are warned: the **Report** button if it's on the Workshop, or a [private report](#report-a-security-problem) with where you got it and its SHA-256.

If the scan finds something that was running, the sure way is to install Windows again.

## For addon makers and contributors

- **Found a hole in your own addon?** Upload a fixed version. If people are in danger until then, tell us and we can take the old one down.
- **Say what your addon does** outside the game: going online, starting a program, saving something about the player. The Workshop's [rules](https://kerosene.gg/workshop/rules/) ask for it.
- **Never put keys, tokens or passwords in a commit or an addon.** If it happened, make a new one first: deleting the commit isn't enough.
- **Is your pull request a security fix?** Report the problem privately first. A public pull request shows everyone the hole before the fix is out.
- **Changing how files are downloaded, checked or moved?** Read [docs/WORKSHOP.md](docs/WORKSHOP.md#how-it-stays-safe) first, and add a test that tries to break it.
