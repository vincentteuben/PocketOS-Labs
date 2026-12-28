# CASIBARI on an Android phone

[CASIBARI-1.1.apk](../CASIBARI-1.1.apk) is the browser page as an app, for Android 8
and later. Download it on the phone, open it and allow the installation. It is not in
the Play Store, so Android warns about an unknown maker. The app works without internet and
asks for no permissions. The back button goes to the menu with the fields.

```sh
python3 tools/build_casibari.py web
python3 android/build.py casibari my.keystore                  # What it needs is in the file.
node android/test.cjs casibari android/CASIBARI-1.1.apk        # The page inside the app, in Chromium.
```

An update must be signed with the same key as the app on the phone. That key is not in this
repository, so whoever builds their own version has to remove the old app first.
