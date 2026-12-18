# Blobby Volley 2 for Android TV (armeabi-v7a)

Built entirely by GitHub Actions (`.github/workflows/android.yaml`).

* Every push to `master` publishes `blobby-tv.apk` to the rolling release **latest**.
* Tags `v*` create a normal release.
* All builds are signed with `android/blobby.keystore` (fixed on purpose) and have an increasing
  `versionCode`, so a new APK installs over the old one without uninstalling.
* `android/overrides/` holds TV defaults: D-pad controls the left blobby, the right one is the computer.
