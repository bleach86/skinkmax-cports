# Skink Max packages

The apk repository for [Skink Max](https://bleach86.github.io/skinkmax-os/),
a RISC-V computer for the MiSTer FPGA that runs Chimera Linux. It holds
what Skink Max adds to Chimera's own repositories.

## Using it

A Skink Max card has it set up already, so new versions come with:

```
doas apk update
doas apk upgrade
```

and the optional packages install by name, for example:

```
doas apk add fbdoom doom-wad-shareware
```

## What's in it

- `user/riscv64`: what only Skink Max has. The system itself: the kernel
  (`linux-skinkmax`), OpenSBI, `base-skinkmax` and the setup tool
  `skinkmax-config`. GNU coreutils, grep and sed, which Skink Max uses
  in place of Chimera's BSD tools. And optional packages, such as Doom
  and Duke Nukem 3D with their shareware data, tcc and MicroPython.
- `main/riscv64`: Skink Max's own builds of packages that Chimera also
  has (bash, opendoas). This repository is tagged `@skinkmax` on the card,
  so these are installed as `bash@skinkmax` and Chimera's versions never
  replace them.

Each folder's index, `Packages.adb`, is signed with
`skinkmax-packages.rsa.pub`, which `base-skinkmax` also installs in
`/usr/lib/apk/keys` on the card.

## Where it comes from

[skinkmax-cports](https://github.com/bleach86/skinkmax-cports) (branch
`skinkmax`) builds, signs and publishes everything here, this README
included, each time its CI runs. Each publish replaces this
repository's history with one new commit, so send changes to
skinkmax-cports, not here.

Card images are on [skinkmax-os' releases page](https://github.com/bleach86/skinkmax-os/releases).
