# Uplink Developers License: plain-language summary

Source: `docs/license.html` and `docs/Uplink Developers License.doc` in this tree
(© 2003 Introversion Software Ltd). This is a reading of the text for planning
purposes, not legal advice. When in doubt, the license text wins, and anything
beyond private use should be cleared with Introversion in writing.

## What kind of license this is

Source-available, **not** open source. You may modify the code. You may share
your *changes* only in a narrow way, and only as patches to a bought copy of Uplink.

## What it permits

| Activity | Allowed? | Clause |
|---|---|---|
| Running the game / your builds | Yes, unrestricted | 1.2 |
| Modifying your own copy (any amount) | Yes | 2 |
| Keeping your fork in a **private** Git repo that only you can access | Yes, in practice: it is your own copy, not a distribution | 1.3, 2 |
| Translating the game for your own use | Yes (the docs actively encourage it) | `docs/language.html` |
| Building a new platform port for your own use | Yes | 2 |

## What it restricts

| Activity | Allowed? | Clause |
|---|---|---|
| Sharing the original source "as you receive it" | **No** | 1.3 |
| Public GitHub repo, public fork, public gist of the source | **No** (that is verbatim distribution) | 1.3 |
| Adding collaborators to the private repo | **Risky.** Giving others the source is distribution. Only do it with people who own the Dev CD license themselves, or with Introversion's OK | 1.3, 3 |
| Sharing your *modifications* | Only if they are "serious modifications to functionality", and only the files needed to share them | 1.3 |
| Distributing a modified game | Only in **object/executable form**, and it **must refuse to run unless a purchased copy of Uplink is installed**; the readme must say which version is required | 2.1 |
| A stand-alone binary (runs without a bought Uplink) | **No** | 2.2 |
| Distributing for consoles, PDAs, **macOS**, or anything other than Windows PC and Linux | **No** without written permission | 2.3 |
| Distributing **any non-English version** | **No** without written permission | 2.4 |
| Sublicensing, or any other copying not listed | **No**; doing so ends your rights | 3 |

Governing law: UK (clause 8).

## What this means for Uplink ReImagined

1. **Keep the repo private.** Use a private GitHub repo owned by you. Do not
   make it public, do not fork it to public, do not paste source into public issues,
   gists or forums. The `.gitignore` and setup steps in `BUILDING.md` assume this.
2. **Don't invite collaborators** unless they hold their own Dev CD license, or
   until you have written permission from Introversion.
3. **Windows 11 target is fine.** Windows PC and Linux are the only platforms the
   license allows for distribution anyway (2.3).
4. **Localization (D1) is fine to build and use privately.** Distributing a
   non-English build needs Introversion's written permission (2.4). Building the
   string/locale pipeline and shipping it with English only is not affected.
5. **If you ever want to share the mod**, you'd need to:
   - ship binaries/patch files only, never source (2.1);
   - add a launch-time check that a purchased Uplink is installed (for example,
     detect the original install and its `.dat` files) and state the required
     version in a readme (2.1, 2.2). The Dev CD build has the old code-card check
     disabled, so this check does not exist today;
   - keep it English-only unless permitted (2.4);
   - ideally get written OK from Introversion first (the preamble invites contact).
6. **The `.dat` game data in `uplink/bin` and `Installer/data` is Introversion's
   content.** It's fine in your private repo; never put it anywhere public.
7. **Third-party code in `contrib/` and vcpkg** (SDL2, SDL2_mixer, FreeType, FTGL,
   libtiff, libmikmod, zlib) carry their own permissive/LGPL licenses. They don't
   change the above. If you ever distribute binaries, include their notices and keep
   LGPL libraries (libmikmod, possibly SDL2_mixer codecs) dynamically linked.
