# CI/CD

GitHub Actions checks every pull request and builds the game; a version tag makes a release build.
Workflows: `.github/workflows/`. Packaging itself is `Scripts/BuildGame.sh` ([Rendering-and-Builds.md](Rendering-and-Builds.md)), the same script you run locally.

## What runs when

| Workflow | Runs on | When | What it checks or makes |
|---|---|---|---|
| **Checks** | GitHub's machines (~30 s) | Every pull request; pushes to `main` and `Development` | Assets are stored in Git LFS (not as real binaries), no file over 10 MB outside LFS, no generated folders (`Binaries`, `Saved`, ...) committed, `.uproject`/JSON files parse, no merge-conflict markers, shell scripts pass `shellcheck`. |
| **Build** | The team's Linux build machine | Pull requests into `main` or `Development`; pushes to them | C++ compiles in Development and Shipping; the game cooks (every asset in the cooked maps loads) and packages. |
| **Build** (manual) | The team's Linux build machine | Actions → Build → *Run workflow* | Same, in Development or Shipping, and uploads the packaged game to download from the run page (kept 14 days). Use this for a playtest build of any branch. |
| **Release** | The team's Linux build machine | Pushing a tag `v*` | Shipping build, archived as `WordsWeNeverSaid-<version>-Linux.tar.gz` and attached to a **draft** GitHub release. |

A red **Build** on your pull request means the change would break the game for everyone: open the failed run, read the step that failed, and download `build-logs-*` from the run page for the full cook log. Common causes: a Blueprint or asset that references something deleted or renamed outside Unreal, a map missing from `+MapsToCook`, C++ that only compiles in the editor.

Run the fast checks yourself before pushing:

```bash
python3 Scripts/CI/check_repo.py
```

## Making a release

1. Set `ProjectVersion` in `Config/DefaultGame.ini` (for example `0.2.0`), commit, and merge it.
2. Tag that commit and push the tag:
   ```bash
   git tag v0.2.0
   git push origin v0.2.0
   ```
   A tag with a dash (`v0.2.0-playtest`) makes a pre-release. The workflow fails if the tag and `ProjectVersion` differ.
3. When the Release run is green, open **Releases** on GitHub, check the draft (notes are generated from the merged pull requests), and press **Publish**. The repository is public, so a published release is downloadable by anyone; nothing is public until you publish.

## The build machine (self-hosted runner)

GitHub's own machines have no Unreal Engine and too little disk for it, so the Build and Release jobs run on a team laptop that has Unreal 5.8 in `/opt/unreal-engine`: runner **rana-laptop**, label `unreal`.

- Jobs only run while that laptop is **on and logged in**. Otherwise they wait in the queue (up to 24 hours) and start when it comes back.
- The runner is a systemd user service in `~/actions-runner`, working folder `~/actions-runner/_work` (about 10 GB once warm). Builds run at low priority so the desktop stays usable; a cook still uses a lot of RAM, so avoid a big editor session during a build.
  ```bash
  systemctl --user status github-runner     # running?
  systemctl --user restart github-runner
  journalctl --user -u github-runner -f     # its log
  ```
- First build on a fresh runner takes ~15 min (full compile, LFS download, shader cache); later builds take a few minutes.
- **Security:** the repository is public, so the Build job never runs for pull requests from forks (only branches of this repository), and fork pull requests from outside contributors need a maintainer's approval before any workflow runs. Only add trusted people as collaborators: their branches run on this laptop.

### Moving the runner or adding a Windows one

Install a runner on another machine from **Settings → Actions → Runners → New self-hosted runner** and give it the label `unreal`. For Windows builds, add a job to `build.yml` with `runs-on: [self-hosted, Windows, X64, unreal]` that runs `Scripts\BuildGame.bat`; until a Windows runner exists such a job would wait in the queue forever, which is why there is none yet.

To remove this laptop's runner: `systemctl --user disable --now github-runner`, then `~/actions-runner/config.sh remove` with a removal token from the same Settings page.

## Suggested repository settings

Protect `Development` and `main` (Settings → Branches): require a pull request, and require the **Repository** and **Package** checks to pass before merging.
