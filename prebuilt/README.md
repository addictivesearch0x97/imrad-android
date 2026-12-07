# Prebuilt Android libraries

Ready-made `libimrad.so` builds, checked in so the library can be used without
an Android SDK/NDK on the machine.

| Directory | ABI | Source commit |
| --- | --- | --- |
| `arm64-v8a/` | arm64-v8a (phones, the Redmi test device) | `0cd396a` |

`ANDROID.md` section 4 explains how to put one of these into an already
installed APK (repack + `zipalign -P 16` + `apksigner`), and how to fetch a
newer build from the `libimrad-<sha>` git tags that CI publishes.

These files are build outputs. They are committed on purpose: GitHub artifact
downloads go through hosts that are not reachable from every network, and the
point of this directory is to have the binary inside the repository itself.
