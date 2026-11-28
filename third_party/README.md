# third_party

Hier liegt cspot als Git-Submodul (Spotify-Connect-Empfänger):

```bash
git submodule add https://github.com/feelfreelinux/cspot third_party/cspot
git submodule update --init --recursive
```

Ohne diesen Ordner baut die Firmware mit einem Platzhalter (keine Spotify-Wiedergabe auf der Box).
