# RetroArch for Tizen (native)

> [!NOTE]
> **Bu proje tamamen yapay zekâ ile yapıldı.** Kodu, derleme betikleri ve belgeleri bir yapay zekâ
> asistanı tarafından yazıldı.

> [!WARNING]
> **Erken sürüm, gerçek TV'de denenmedi.** CI'da her şey derleniyor ama henüz bir TV'de
> çalıştırılmadı. Kendi TV'nizde ne olduğunu (model, yıl, Tizen sürümü) issue olarak bildirin.

[English](README.md) · **Türkçe**

[RetroArch](https://github.com/libretro/RetroArch)'ın Samsung Tizen TV'lere native portu, `.tpk`
olarak paketlenir. Web sürümünden ([retroarch-tizen](https://github.com/Sype0/retroarch-tizen),
TV tarayıcısında WebAssembly) farklı olarak RetroArch ve çekirdekler ARM makine koduna derlenir
ve OpenGL ES ile doğrudan ekrana çizer; arada tarayıcı yoktur.

Gerçek RetroArch arayüzü gelir: XMB/Ozone/RGUI menüleri, shader'lar, kayıt durumları, geri sarma,
run-ahead, başarımlar, netplay, oynatma listeleri ve veritabanı taraması.

## Nasıl çalışır

Samsung TV'ler üçüncü parti uygulamaları yalnızca web (`.wgt`) ya da .NET (`.tpk`) paketi olarak
kurar. Bu yüzden paket, `lib/libretroarch.so`'yu yükleyip başlatan küçük bir C# uygulamasıdır
([`app/`](app/)). Gerisi RetroArch'ın kendi C kodu ve dört Tizen sürücüsüdür: görüntü (EGL +
OpenGL ES, tam ekran Wayland penceresi), kumanda/klavye, gamepad (Ecore joystick olayları) ve
ses (Tizen `audio_out`). [`native/apply.py`](native/apply.py) bunları değiştirilmemiş bir
RetroArch sürümüne ekler, [`native/Makefile.tizen`](native/Makefile.tizen) derler.

Çekirdekler aynı Tizen derleyicisiyle kaynaktan derlenir ([`cores/cores.txt`](cores/cores.txt)):
libretro'nun hazır Linux ARM çekirdekleri hard-float ABI kullanır, Tizen ise soft-float'tır;
o çekirdekler yüklenmez. Bu yüzden menüdeki *Çekirdek İndirici* gizlidir.

## Sistemler

NES, SNES, Game Boy / Color, GBA, Mega Drive / Master System / Game Gear / Mega-CD, 32X,
PlayStation (ARM dynarec), PC Engine, Neo Geo Pocket, WonderSwan, Virtual Boy, Atari 2600, Lynx,
Doom, Arcade (FinalBurn Neo, MAME 2003-Plus), Nintendo 64 (Mupen64Plus-Next, GLES).

## Kurulum

1. `RetroArch.tpk`'yi [Actions](../../actions) çıktılarından ya da [Releases](../../releases)
   sayfasından indirin.
2. TV yalnızca **kendi Samsung sertifikanızla** imzalı paketleri kabul eder. Tizen Studio'nun
   Certificate Manager'ıyla (Samsung sertifikası, TV, TV'nizin DUID'i) imzalayın:

   ```sh
   tizen package -t tpk -s <profiliniz> -- RetroArch.tpk
   ```

3. TV'de Geliştirici Modu'nu açın (Uygulamalar → `12345` → açık, bilgisayarın IP'si, yeniden
   başlat), sonra kurun:

   ```sh
   sdb connect <tv-ip>
   tizen install -n RetroArch.tpk -t <cihaz-adı>
   ```

CI'ın sürümleri sizin için imzalaması için sertifikaları repo secret'ı olarak ekleyin:
`TIZEN_AUTHOR_P12` / `TIZEN_DISTRIBUTOR_P12` (`.p12` dosyalarının base64'ü) ve
`TIZEN_AUTHOR_PASSWORD` / `TIZEN_DISTRIBUTOR_PASSWORD`.

**Gereksinim:** .NET uygulaması çalıştırabilen, Tizen 5.0 veya yenisi (2019+) bir Samsung TV.
Tizen 4.0 (2018) TV'ler eski Wayland kütüphanesini kullandığı için henüz desteklenmiyor.

## Oyun yükleme

ROM'lar USB bellekten okunur: menüde **İçerik Yükle** `/opt/media`'da açılır, TV bellekleri oraya
bağlar (`USBDriveA1`, …). **İçerik İçe Aktar → Dizin Tara** bunlardan oynatma listesi yapar.
Taramadan önce bir kez **Çevrimiçi Güncelleyici → Veritabanlarını Güncelle**'yi çalıştırın;
shader ve overlay'ler de aynı yerden indirilir (*GLSL Shader'larını Güncelle*, *Overlay'leri
Güncelle*). Paket küçük kalsın diye bunlar pakete konmadı.

## Kumanda

| Tuş | İşlev |
| --- | --- |
| Yön tuşları | D-Pad |
| OK | B (menüde onay) |
| Geri | A (menüde geri) |
| Kırmızı / 0 / Info / Tools | RetroArch menüsü |
| Oynat / Yeşil | Start |
| Sarı | Select |
| Mavi / 2 | X / Y |
| 1 / 3 | L / R |
| CH+ / CH− | Durum kaydet / yükle |
| Duraklat (veya tek Oynat/Duraklat tuşu) | A (menüde geri, Geri ile aynı) |
| ⏩ / ⏪ | İleri sar / geri sar (basılı tut) |

Kumanda RetroArch'a *TV Remote* adlı bir gamepad olarak görünür; *Ayarlar → Giriş*'ten her
kontrolcü gibi yeniden atanabilir. Menü, durum kaydet/yükle, ileri/geri sarma klavye
kısayollarıdır ve 1. oyuncu hangi cihaz olursa olsun çalışır. Gamepad takılırsa 1. oyuncu olur,
kumanda ondan sonra gelir. Gamepad'in Guide tuşu menüyü açar. Çıkmak için menüden
**RetroArch'tan Çık**.

## Kayıtlar (log)

RetroArch, uygulamanın veri klasöründe `logs/retroarch.log` yazar; açılıştaki ilk mesajlar aynı
yerde `stderr.log`'a ve dlog'a (`sdb dlog RetroArch:*`) gider.

## Teşekkürler

Bu bir port, yeniden yazım değil. Çalışan kodun neredeyse tamamı RetroArch ve libretro
çekirdekleridir: [RetroArch katkıcıları](https://github.com/libretro/RetroArch/graphs/contributors)
ve her çekirdeğin geliştiricileri. Derleme, değiştirilmemiş upstream kaynakları tüm geçmişiyle
kullanır; bu repo yalnızca Tizen katmanını ekler.

Tizen dosyaları mevcut RetroArch kodundan uyarlandı ve telif bildirimlerini korur:
`Makefile.tizen` ← `Makefile.webos` (webOS portu: cscd98, Davey-Hughes, Ningyuan Li, pstef ve
diğerleri), `tizen_ctx.c` ← `android_ctx.c`, `tizen_input.c` ← `linuxraw_input.c`,
`tizen_joypad.c` ← `ps4_joypad.c` (Hans-Kristian Arntzen, Daniel De Matteis, Michael Lelli,
CatalystG).

## Lisans

RetroArch gibi GPLv3. Çekirdekler kendi lisanslarını korur.
