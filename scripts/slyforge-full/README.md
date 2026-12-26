# Full Studio preview for Windows x64

The manual **SlyForge Studio full preview** workflow combines existing outputs from the Windows Workbench and host workflows. It runs one additional Windows job. It never publishes a GitHub Release, signs the preview, pushes a commit or installs software on a contributor's PC.

## Preparing a revision

1. Merge the workflow definition into the default branch so that GitHub lists it under **Actions**. Choose `main` or `feature/slyforge-astra-studio` in the workflow selector.
2. On that exact branch and commit, obtain successful runs of `slyforge-workbench.yml` and `slyforge-host.yml`. If a path filter skipped a job, dispatch only the missing workflow for that same revision. The Workbench ZIP must include the motion reader, bridge, nlohmann-json notice and four standalone project snapshots.
3. Run **SlyForge Studio full preview**. Leave the two IDs blank to select the latest matching successful run of each workflow. For an explicit pair, enter the numeric run IDs from the Actions URLs. An expired artifact, mismatched SHA, older attempt, fork, pull-request workflow or missing digest stops assembly.
4. Download `SlyForge-Studio-Full-win-x64.zip` from the successful run. Check its SHA-256 against the job summary. The artifact has a seven-day retention period and the repository's visibility. It contains an unsigned Windows preview. See `READ-ME.txt` inside the ZIP for setup and removal.

## Provenance and boundaries

The only authenticated process is the isolated artifact reader, with the temporary Actions read token. It checks the workflow filename, repository, branch, revision, run result, timestamp, artifact identity, length and GitHub SHA-256 before any input is used. It never passes credentials to a download redirect. The other steps have neither a configured custom secret nor a stored checkout credential.

The host provides its own file checksums and commit, run and attempt identifiers. Assembly checks its dependency manifest, AMD64 executables and notices. Studio consumes `Sly3-Release.exe` and its runtime dependencies at two different paths. The package stores one copy and expands it into separate regular files under `WorldEditor` and `GuestRuntime`. The native editor module is exclusive to `WorldEditor`. The separate launcher is excluded.

The existing Workbench helper republishes only the WPF assembly using those two real host paths. The dependency and runtime configuration must still match the original ZIP. The compiled editor is checked for its embedded guest SDK hashes and both runtime hashes. No native game, shader, launcher, validator or guest toolchain is rebuilt.

The four source checkouts in `downloads/slyforge-sdk/universal/Samples`, Astra Jetpack Pro and all five packages are bound to `universal/SHA256SUMS.txt`. Project snapshots must match the checkout byte for byte. Open `Samples/astra-jetpack-pro/Astra Jetpack Pro.slyn` to edit the model, materials, animation, sound and C++ source. A separate GLB matches the editable model inside the project. Users choose which mods to import and approve in SafeHouse.

The final ZIP is extracted on the runner. The setup's isolated staging path runs there without writing shortcuts, invoking the Microsoft installer, changing registration or launching a game. The staged CLI doctor and WPF model, atmosphere and workbench checks exercise the installed file set. They do not prove interactive setup on a user's PC, physical GPU behavior or a campaign playthrough.

## Runtime and source notices

- Setup uses the Windows .NET Framework. It checks for an existing x64 .NET 9 Desktop runtime. If one is absent it offers the official Microsoft installer after explicit confirmation. The workflow verifies the [publisher's SHA-512](https://dotnetcli.blob.core.windows.net/dotnet/release-metadata/9.0/releases.json) and Authenticode signature. The preview does not silently install, update or remove a system runtime.
- The [Blender 4.5.18 Windows ZIP](https://download.blender.org/release/Blender4.5/) remains unmodified. Its [matching source archive](https://download.blender.org/source/blender-4.5.18.tar.xz), original license directory and copyright notices accompany the download. Changing Blender versions requires updating both archives, pins, license checks and expected inventory. See [Blender licensing](https://www.blender.org/about/license/).
- The Windows host uses the same [minimal FFmpeg recipe](../ffmpeg-minimal.sh) as the game release. The archive contains the corresponding FFmpeg 7.1.1 source. See `WorldEditor/licenses/ffmpeg` for the license and exact build configuration.
- The source repository contains the assembly scripts and hashes. All vendor archives, generated installers and preview inputs remain outside Git. No dumps, private projects, game extractions, credentials or hardware-specific logs belong in this ZIP.

Setup uses a fresh per-revision directory and a temporary sibling before the final rename. It never replaces an existing version or takes over file associations. If staging fails, it reports the separate unfinished folder for manual review.
