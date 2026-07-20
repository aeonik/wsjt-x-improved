# WSJT-X Improved source snapshot mirror

This is an unofficial Git mirror of the WSJT-X Improved PLUS 2.7.1
`250106-RC8` source snapshots published by Uwe Risse, DG2YCB, on
[SourceForge](https://sourceforge.net/projects/wsjt-x-improved/files/WSJT-X_v2.7.1/Source%20code/).
The software is licensed under GPLv3; see [COPYING](COPYING).

SourceForge publishes this release as three complete source archives because
the main-window layout is selected at build time. This repository preserves
those snapshots as branches:

| Branch | Published layout |
| --- | --- |
| `main` | Standard WSJT-X layout |
| `layout/al` | Alternative layout optimized for smaller screens |
| `layout/widescreen` | Widescreen layout with a larger Band Activity area |

Each branch contains the unpacked `src/wsjtx.tgz` source tree from its
corresponding SourceForge superbuild archive, plus this mirror metadata. To
start work on a layout, switch to its branch, for example:

```sh
git switch layout/al
```

Changes that do not touch the layout-specific files can usually be applied to
all three branches with a merge or cherry-pick. The published variants differ
primarily in `widgets/mainwindow.cpp`, `widgets/mainwindow.h`,
`widgets/mainwindow.ui`, and `widgets/about.cpp`.

## Imported archives

The original wrapper archives are retained locally under `source-archives/`
and intentionally excluded from Git. Their SHA-256 checksums are:

```text
85a8d4a71198f6060a184c4831b0ab63aac9585b0d25e82d00ae5ad426f08fda  wsjtx-2.7.1-devel_improved_PLUS_250106-RC8.tgz
c1129e10d6439ec06b1c6b025d930163a90b14eab2f0bfd2162d20b24c1feffb  wsjtx-2.7.1-devel_improved_AL_PLUS_250106-RC8.tgz
b605f782c9cee8d332930f3adcf013e5b129983cb5d0dc4f6c0fca843adad1dc  wsjtx-2.7.1-devel_improved_widescreen_PLUS_250106-RC8.tgz
```

This repository is a source snapshot mirror, not the upstream development
repository and not an official WSJT-X or WSJT-X Improved project.
