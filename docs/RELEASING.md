# Releasing

One workflow, `.github/workflows/ci.yml`, carried over from SigenStorPanel:

| Event | What happens |
|---|---|
| Any push to `dev` or `main`, and any pull request | The simulator and both firmware images are built, and the logic checks run |
| A push to `main` | The firmware is also packaged, and the installer is published to Pages with it, once Pages is switched on (below) |
| A `v*` tag | A GitHub Release is also cut, with the images for both boards attached |

0.1.0 was the first release, then 0.1.1 to 0.1.7, then 0.2.0 and 0.2.1. For each, `main` and its tag are the
same commit, Pages serves the installer, and the Release carries the four images. The
path from a push to `main` to the published installer and Release has run end to end.
0.1.1 is the first version a panel in use can be offered over Wi-Fi.

This session of Claude cannot push tags or create Releases. A Release is drafted from the
owner's own machine (`gh release create vX.Y.Z --draft --target <commit on main>`) and
published by the owner; publishing creates the tag, which starts the workflow that
attaches the images.

## Two boards, two builds

| Board | Build | Slug | Read by its updater |
|---|---|---|---|
| V1.1, V1.2, V1.3 | `panel` | `panel-9` | `https://markab.github.io/SkyRadar/panel-9/manifest.json` |
| V2.0 | `panel-v2` | `panel-9-v2` | `https://markab.github.io/SkyRadar/panel-9-v2/manifest.json` |

The slug is compiled into each image. A panel asks only for its own slug's manifest and
refuses one whose `board` field names another, so an update can never put one board's
firmware on the other. The first flash is the one place a person chooses: the installer
page has a button for each board and says how to tell them apart.

The installer and the updater read the same manifest. Whatever `main` advertises there is
what new installs get and what panels in use are offered.

## Switching it on (once)

One setting on github.com cannot be made from a workflow. In the repository's
**Settings**: **Pages, Build and deployment, Source: GitHub Actions.**

Do it before the first push to `main`; until it is set, the `pages` job fails on `main`
and the other jobs still pass. After that push the installer is at
<https://markab.github.io/SkyRadar/>.

Pushes to `dev` build and test but publish nothing. To publish from another branch,
change `PUBLISH_BRANCH` at the top of `.github/workflows/ci.yml` and the `if` of its
`pages` job, and allow that branch under **Environments, github-pages, Deployment
branches and tags**.

## Cutting a release

1. Bump `PUCK_FW_VERSION` in `src/board_config.h`. **This is the gate.** A push to `main`
   without a bump republishes the same version, which no panel will install.
2. Run the checks: `build/skyradar-sim --selftest` and `pio run -e panel -e panel-v2`.
3. Merge `dev` into `main` and push. Pages now offers the new version to installs and
   updates.
4. Tag it to match, and push the tag:

   ```bash
   git tag v0.1.0
   ```

   ```bash
   git push origin v0.1.0
   ```

   Packaging refuses a tag that differs from `PUCK_FW_VERSION`, so a Release never
   advertises a version the firmware does not report.

## Checking a build locally

```bash
pio run -e panel -e panel-v2 && tools/package_release.sh
```

This writes `dist/panel-9/` and `dist/panel-9-v2/`, each with `firmware.bin` (the update
image), `merged.bin` (the whole flash from offset 0, bootloader at 0x2000) and
`manifest.json`. Each `merged.bin` is byte-identical to PlatformIO's own
`firmware.factory.bin` for that build.

To try the installer page, serve `web/installer/` with `dist/`'s contents copied in, from
`localhost` (WebSerial needs HTTPS or localhost), in Chrome or Edge.

## Flashing without the installer

```bash
pio run -e panel -t upload
```

Use `-e panel-v2` for a V2.0 board. Or, with esptool and a packaged image:

```bash
esptool --chip esp32p4 --baud 460800 write-flash 0x0 dist/panel-9/merged.bin
```
