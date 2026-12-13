# Releasing

One workflow, `.github/workflows/ci.yml`, carried over from SigenStorPanel:

| Event | What happens |
|---|---|
| Any push to `dev` or `main`, and any pull request | The simulator and both firmware images are built, and the logic checks run |
| A push to `main` | The firmware is also packaged, and the installer is published to Pages with it, once Pages is switched on (below) |
| A `v*` tag | A GitHub Release is also cut, with the images for both boards attached |

Nothing has been released yet: the version is 0.1.0, `main` holds no firmware, and Pages
is off. None of this has run end to end; the packaging step has been run by hand.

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

On github.com, in the repository's **Settings**:

1. **Pages, Build and deployment, Source: GitHub Actions.**
2. **Secrets and variables, Actions, Variables, New repository variable:**
   `PAGES_ENABLED` = `true`. The Pages job is skipped until this is set, so pushes to
   `main` do not fail before Pages exists.
3. Re-run the latest CI run on `main`. The installer is then at
   <https://markab.github.io/SkyRadar/>.

### Publishing from `dev` for now

While the firmware is being brought up on the panel, the installer and updates can be
published from `dev`, with nothing merged to `main`. Two more settings:

4. **Secrets and variables, Actions, Variables:** `PAGES_BRANCH` = `dev`.
5. **Environments, github-pages, Deployment branches and tags:** add `dev`. GitHub creates
   this environment the first time Pages is set to GitHub Actions, allowing only the
   default branch; without this the deploy is refused.

Then re-run the latest CI run on `dev`. To go back to publishing from `main`, delete
`PAGES_BRANCH`.

**The repository is private today.** Pages on a private repository needs a paid GitHub
plan. The published site is public either way, and has to be: a panel fetches its updates
from it without a token. Making the repository public is the other route; it has no
licence file yet, which is worth settling first.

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
