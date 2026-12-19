# Recompile your own GameHouse game for HouseNX

[Indonesia](#bahasa-indonesia) · [English](#english) · [Controller integration](#controller-integration) · [Install your library](../README.md#add-your-own-games)

HouseNX launches GameHouse PC titles that you have already ported to native Switch NROs. The prompts below are instructions for a coding agent working on **your own authorized local files**. An agent cannot guarantee a working port from an arbitrary PC executable. No game, conversion engine or compatibility runtime ships with this repository.

## Bahasa Indonesia

Ganti bagian dalam tanda `<...>` lalu salin blok ini ke agen yang bisa mengakses proyek lokalmu. Gunakan direktori kerja baru di luar repo HouseNX. Kalau sudah punya NRO, langsung ikuti [panduan library](../README.md#add-your-own-games).

```text
Bantu saya membuat port native Nintendo Switch ARM64 dari game GameHouse PC yang
saya sediakan dan berhak saya port. Kerjakan sampai tahap yang bisa diuji.
Gunakan bahasa Indonesia dalam laporan.

Judul dan versi GameHouse = <judul, versi dan bahasa instalasi PC>
Folder sumber = <source code atau folder instalasi GameHouse bebas DRM>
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
   Bedakan executable game dari launcher koleksi atau installer GameHouse.
   Buat profil terpisah untuk setiap judul, versi dan bahasa. Catat hash
   EXE, nama berkas data lokal, lokasi konfigurasi dan format save. Jangan
   menyalin alamat fungsi, offset maupun format resource dari judul lain.
   Identifikasi arsitektur, engine, dependensi, API grafis dan audio,
   input, lokasi save serta kebutuhan memori. Periksa toolchain devkitPro,
   devkitA64 dan libnx. Utamakan port dari source code jika tersedia.
   Jika hanya ada biner x86 yang boleh direkompilasi, cek kelayakan
   rekompilasi statis sebelum menjanjikan hasil. Untuk PE32, petakan
   section, entry point, import, relokasi, callback dan jump table.
   Dokumentasikan cabang tak langsung atau kode dinamis yang belum
   terpecahkan. Bila tidak layak, tunjukkan bukti dan input yang diperlukan.

2. Buktikan jalur native
   Periksa WinMain, message loop, WM_TIMER, input mouse dan keyboard,
   blit GDI atau DirectDraw, serta panggilan audio berdasarkan import
   yang benar-benar ada. Uji transparansi sprite, koordinat klik dan
   kecepatan simulasi pada resolusi asli game sebelum scaling ke layar.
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
   dan FPS bila didukung. Ikuti bagian In-game pause menu untuk + dan -.
   Jeda simulasi, timer dan audio. Sediakan Resume serta Back to Launcher.
   Saat keluar, selesaikan penyimpanan sebelum kembali ke HouseNX.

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
   pribadi lalu cek katalog, hash dan switch/HouseNX/games/<id>/<id>.nro.
   Simpan save, config dan log di direktori yang sama dengan NRO game.
   Impor save lama dari /switch/<id>/ hanya bila data baru belum ada.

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
Build a native Nintendo Switch ARM64 port of the GameHouse PC title I
provide and am authorized to port. Work through implementation and verification.

GameHouse title = <PC title, version and installation language>
Source = <local source tree or DRM-free GameHouse installation>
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

1. Distinguish the game executable from a GameHouse collection launcher
   or installer. Keep a per-title, per-build profile with the language,
   executable hash, local data files, settings and save format. Never assume
   offsets, APIs or resource layouts match a different GameHouse title.
   Inventory the architecture, engine, dependencies, graphics, audio, input,
   saves, memory needs and available devkitPro, devkitA64 and libnx tools.
   Prefer a source port when possible. For an authorized x86 binary,
   assess static recompilation first. For PE32 identify sections, entry
   point, imports, relocations, callbacks and jump tables. Record unresolved
   indirect branches and dynamic code. If blocked, give evidence and say
   what input is missing.

2. Check which WinMain, message pump, WM_TIMER, mouse, keyboard, GDI,
   DirectDraw and audio calls are actually present. Verify sprite transparency,
   pointer hit testing and simulation speed at the original resolution.
   Prove one testable function and one rendered frame. For a binary port,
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
   clicks, sticks, WASD, arrow keys and FPS where supported. Integrate the
   In-game pause menu for + and - together. Pause simulation, time and
   audio. Offer Resume and Back to Launcher. Finish saving on normal exit.

4. Build a self-contained NRO with nacptool, elf2nro, NACP and RomFS.
   Limit it to 512 MiB. Use a stable ID of 1 to 40 lowercase ASCII letters,
   digits, underscores or hyphens, excluding housenx. Use three numeric
   version components of up to 5 digits and 15 characters total including
   dots. Match the profile ID to the manifest ID. Create library/games.json
   inside the workspace following the HouseNX README. Preserve other
   entries. Back up any existing output archive. From the HouseNX root run
   python3 tools/pack.py --library "<absolute path to games.json>".
   Keep dist/HouseNX-Library.zip private. Verify its catalog, hashes and
   switch/HouseNX/games/<id>/<id>.nro. Keep the save, config and log in
   this game directory. Import old saves from /switch/<id>/ only when
   no new save or backup exists.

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

## In-game pause menu

The optional [pause header](../include/housenx/pause.hpp) runs inside a GameHouse port using libnx. It expects a 1280 × 720 RGB565 framebuffer and an initialized PadState. It is independent of the launcher process.

1. With Python and Pillow installed, run `python3 tools/pause_text.py <build-dir>/pause_text.inc` from HouseNX. Add `<build-dir>` and the HouseNX `include/` directory to your game compiler's include path, then include `<housenx/pause.hpp>`. Text is rendered at build time.
2. Keep one `housenx::Shortcut` across frames. After polling the pad, pass mutable `u64 down`, `u64 held` and the current millisecond count to `shortcut.read(down, held, ms)` **before** ordinary mappings. Use its adjusted masks for gameplay. A solo + release also returns `Command::Pause` so a missed button cannot close the game. Only request a user-initiated exit after confirming Back to Launcher. A short solo − is replayed once.
3. For `housenx::Command::Pause`, suspend simulation, freeze audio mixing and record the pause start. Run the menu in the main thread. Supply a callback that restores the frozen frame on each redraw, calls `overlay.draw(pixels, strideBytes / 2)` and presents it. Adapt the drawing routine if your port uses a different framebuffer format.
4. If the menu returns false, subtract paused time from the game clock, reset the last input timestamp, release held virtual keys and clicks, then wait for physical input to return to neutral. Resume audio without advancing paused sample positions.
5. If it returns true, send the same clean quit request as a normal exit. Back to Launcher schedules the HouseNX NRO through libnx before returning. Save and close the game normally. A missing launcher or rejected next-load request leaves the player in the pause menu. System shutdown also requests clean exit.

Test pressing + first, − first, both together, a held A, touch, B, a missing launcher, save reload and return through a supported homebrew menu. Preserve the launcher's canonical filename.
