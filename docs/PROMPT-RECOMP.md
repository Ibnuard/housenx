# Recompile your own game for HouseNX

[Indonesia](#bahasa-indonesia) · [English](#english) · [Controller integration](#controller-integration) · [Install your library](../README.md#add-your-own-games)

HouseNX loads native Switch homebrew. The prompts below are instructions for a coding agent working on **your own authorized local files**. An agent cannot guarantee a working port from an arbitrary PC executable. No game, conversion engine or compatibility runtime ships with this repository.

## Bahasa Indonesia

Ganti bagian dalam tanda `<...>` lalu salin blok ini ke agen yang bisa mengakses proyek lokalmu. Gunakan direktori kerja baru di luar repo HouseNX. Kalau sudah punya NRO, langsung ikuti [panduan library](../README.md#add-your-own-games).

```text
Bantu saya membuat port native Nintendo Switch ARM64 dari game yang saya
sediakan dan berhak saya port. Kerjakan sampai tahap yang bisa diuji.
Gunakan bahasa Indonesia dalam laporan.

Folder sumber = <path lokal ke source code atau instalasi bebas DRM>
Folder kerja = <path baru di luar repo HouseNX>
Repo HouseNX = <path lokal ke checkout HouseNX>
Judul NACP = <judul ASCII, 1 sampai 60 karakter>
ID game = <id unik seperti mygame>
Versi = <contoh 1.0.0>

Batas kerja
- Baca sumber asli tanpa mengubahnya. Gunakan folder kerja untuk kode,
  hasil konversi, pengujian dan build. Jangan ubah resolusi atau mode
  layar desktop. Jika butuh referensi PC, gunakan mode windowed.
- Gunakan hanya input lokal yang diizinkan. Jangan mengakali lisensi,
  DRM atau anti-cheat. Jika input tidak cocok, jelaskan hambatannya.
  Jangan unggah file, membuat rilis publik, atau memasukkan game ke Git.
- Target akhir berupa NRO native tanpa Wine, FEX, JIT atau emulator
  CPU saat game berjalan. HouseNX hanya menjalankan NRO.

1. Periksa kelayakan
   Catat format, arsitektur, engine, dependensi, API grafis dan audio,
   input, lokasi save serta kebutuhan memori. Periksa toolchain devkitPro,
   devkitA64 dan libnx. Utamakan port dari source code jika tersedia.
   Jika hanya ada biner x86 yang boleh direkompilasi, cek kelayakan
   rekompilasi statis sebelum menjanjikan hasil. Untuk PE32, petakan
   section, entry point, import, relokasi, callback dan jump table.
   Dokumentasikan cabang tak langsung atau kode dinamis yang belum
   terpecahkan. Bila tidak layak, tunjukkan bukti dan input yang diperlukan.

2. Buktikan jalur native
   Mulai dari satu fungsi yang hasilnya bisa dibandingkan dan satu frame
   yang bisa dirender. Untuk jalur biner, terjemahkan kode teridentifikasi
   lebih dulu ke C++ atau IR lalu kompilasi AArch64. Verifikasi register,
   flags, stack, ukuran pointer dan calling convention dengan tes kecil.
   Laporkan fungsi yang belum didukung. Jangan menyamarkan stub sebagai
   implementasi yang sudah selesai. Lanjutkan ke menu dan satu sesi main.

3. Pisahkan kode game dari lapisan platform yang bisa dipakai ulang
   Implementasikan rendering dengan rasio asli, koordinat kursor yang
   sesuai viewport, audio dengan buffer, timing, input dan file I/O.
   Pakai RomFS untuk data baca-saja dan direktori save per ID di SD.
   Jangan menimpa save asli. Gunakan swkbd untuk input teks bila perlu.
   Baca src/controls.hpp dan bagian Controller integration di
   docs/PROMPT-RECOMP.md. Terapkan profil global dan override per game.
   Tangani tombol ditekan dan dilepas, klik, stick, WASD, tombol panah
   dan FPS bila didukung. Sisakan + untuk keluar dengan aman.

4. Buat paket lokal
   Gunakan nacptool dan elf2nro untuk NRO mandiri dengan NACP dan RomFS.
   Batasi ukuran sampai 512 MiB. ID terdiri dari 1 sampai 40 karakter
   a-z, 0-9, garis bawah atau tanda hubung. Jangan gunakan housenx.
   Versi terdiri dari tiga angka dipisah titik, maksimal 5 digit tiap
   bagian dan 15 karakter total. Gunakan ID yang sama untuk NRO dan profil.
   Buat library/games.json di folder kerja sesuai README HouseNX.
   Jika ada manifest sebelumnya, pertahankan semua entri lainnya.
   Dari repo HouseNX jalankan python tools/pack.py --library "<path absolut ke games.json>".
   Cadangkan ZIP lama jika ada. Simpan dist/HouseNX-Library.zip secara
   pribadi lalu cek katalog, hash dan switch/<id>/<id>.nro di dalamnya.

5. Verifikasi dan serahkan hasil
   Uji build bersih, startup lewat HouseNX, menu, gameplay, kontrol,
   pergantian profil, audio, save/load, keluar dan buka kembali. Ukur
   frame time dan audio bila memungkinkan. Bedakan hasil host, emulator
   dan Switch fisik. Tandai langkah yang belum diuji secara eksplisit.
   Berikan lokasi artefak, skrip build yang bisa diulang, dependensi,
   bukti tes, masalah tersisa dan langkah instalasi SD. Jangan menyebut
   port selesai berdasarkan build yang sukses saja.
```

## English

Replace the placeholders, then copy the block into a local coding agent with access to your project. Start with a separate work directory outside this repository.

```text
Build a native Nintendo Switch ARM64 port of the game I provide and am
authorized to port. Work through implementation and verification.

Source = <local source tree or DRM-free installation>
Workspace = <new directory outside the HouseNX checkout>
HouseNX = <local checkout path>
NACP title = <1 to 60 printable ASCII characters>
Game ID = <unique id such as mygame>
Version = <for example 1.0.0>

Work locally. Keep the source read-only and leave desktop resolution
unchanged. Use windowed mode for any PC reference run. Do not upload files,
publish the game, commit game data, or circumvent licensing, DRM or
anti-cheat. Target a native NRO without Wine, FEX, JIT or CPU emulation
at runtime. HouseNX only launches NROs.

1. Inventory the architecture, engine, dependencies, graphics, audio, input,
   saves, memory needs and available devkitPro, devkitA64 and libnx tools.
   Prefer a source port when possible. For an authorized x86 binary,
   assess static recompilation first. For PE32 identify sections, entry
   point, imports, relocations, callbacks and jump tables. Record unresolved
   indirect branches and dynamic code. If blocked, give evidence and say
   what input is missing.

2. Prove one testable function and one rendered frame. For a binary port,
   translate identified code ahead of time to C++ or IR, then compile
   to AArch64. Test registers, flags, stack, pointer width and calling
   conventions. Track every unsupported function and stub. Continue through
   the menu and one playable session.

3. Keep the platform layer reusable. Preserve aspect ratio, map cursor
   coordinates to the viewport and implement buffered audio, timing,
   input and file I/O. Store read-only data in RomFS and per-game saves
   on SD, preserving original saves. Use swkbd for text where needed.
   Read src/controls.hpp and Controller integration in docs/PROMPT-RECOMP.md.
   Implement global and per-game profiles, press and release events,
   clicks, sticks, WASD, arrow keys and FPS where supported. Reserve +
   for clean exit.

4. Build a self-contained NRO with nacptool, elf2nro, NACP and RomFS.
   Limit it to 512 MiB. Use a stable ID of 1 to 40 lowercase ASCII letters,
   digits, underscores or hyphens, excluding housenx. Use three numeric
   version components of up to 5 digits and 15 characters total including
   dots. Match the profile ID to the manifest ID. Create library/games.json
   inside the workspace following the HouseNX README. Preserve other
   entries. Back up any existing output archive. From the HouseNX root run
   python3 tools/pack.py --library "<absolute path to games.json>".
   Keep dist/HouseNX-Library.zip private. Verify its catalog, hashes and
   switch/<id>/<id>.nro.

5. Test clean builds, launch from HouseNX, menu, gameplay, control profiles,
   audio, saving, loading, exit and relaunch. Measure frame times and audio
   underruns where possible. Separate host, emulator and real Switch results.
   Explicitly flag untested steps. Return artifact paths, repeatable build
   scripts, dependencies, test evidence, known gaps and SD install steps.
   A successful build alone does not establish that a game is playable.
```

## Controller integration

Include [controls.hpp](../src/controls.hpp) in the game build and load the profiles once at startup. Replace `mygame` with the same ID used in the manifest.

```cpp
#include "controls.hpp"

controls::Profile globalProfile, gameProfile;

void loadControls() {
    globalProfile.load("sdmc:/switch/HouseNX/controls.ini");
    gameProfile.load("sdmc:/switch/HouseNX/controls/mygame.ini");
}

int actionFor(controls::Slot slot) {
    return controls::resolve(globalProfile, gameProfile, slot);
}
```

Pass a slot such as `controls::A` to `actionFor`. A game setting takes priority over Global, then the built-in default applies. Missing files are allowed. Handle the result in your input loop.

- Values 1–255 represent virtual keys. Send matching key-down and key-up events.
- Handle `Click`, `RightClick`, `Keyboard`, `Fps` and `Off` as actions. Run one-shot actions such as the keyboard on a press edge.
- Map `Cursor`, `WASD` and `Arrows` to direction input. Apply a stick dead zone and release keys when the stick returns to center.
- With no profiles, A and ZR click, ZL right-clicks and X opens the keyboard. If two buttons hold the same action, release it only when both are up.

The header resolves settings. The port is responsible for delivering those actions to its game code.
