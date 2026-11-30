# Faz 8: MUZIK KUTUSU, bütün oyunların şarkıları (MEHMET, dal faz8-jukebox, main da0f169 üzerinde)

## Durum: TAMAM

## Tasarım
- `tools/jukebox.py`: her oyunun `muzik.ses`'ini ayrı derler (`sesc`), launcher'ın tamponuna (`$9A00`, en çok 4 KB / `$1000`) bağlar (`ca65` + `ld65`), tek `.dat` yapar:
  başlık `'JB'` + blok/şarkı sayısı, blok tablosu (ofset, uzunluk), şarkı tablosu (24 bayt: ad `"TAG: SARKI"`, blok, tampondaki adres), bloklar.
- `sw/Makefile`: `JUKEBOX = TAG=oyun` listesi (yeni oyun eklemek = bir kelime), `build/game_launcher.bin.dat`; `cart.mem` ve `test` buna bağlı.
- `tools/mkcart.py` (`<oyun>.bin.dat` desteği), `tools/emu6502.py` (kart adres yazmaçları okunur) ve `sw/tests/test_sw.py` `load_low`: MURAT'ın `faz6-doruk`'taki değişikliklerinin aynısı (birleşmede çakışmaması için aynen alındı).
- `sw/games/launcher/main.c`: `k_ek_yukle`'den hemen sonra kart adresi (`jb_a`) = `.dat` başı; MUZIK KUTUSU listesi 15 kendi öğe + jukebox şarkıları (`jb_n`, şu an 43); isimler listede kartuştan okunur, seçilince ses durdurulup bloğu `JB_BUF`'a okur ve `ses_muzik(adres)` çalar. Kanal göstergeleri aynı yoldan çalışır.

## Yapılan düzeltmeler
- **%87 örtüşme kök nedeni ve çözümü (`sw/tests/test_sw.py`)**: Testte `TILSIM: BASLIK` seçilmeden önce `ACILIS FANFARI` çalmaya devam ediyor ve aşağı ok tuşları `sfx_secim` çalıyordu. `k.apu_log = []` temizliği `press(k, 0x80, 3, 1)` öncesinde yapıldığı için, `A` işlenip yeni şarkı başlayana kadar geçen ilk 6 karede eski şarkı/efektten ~13-14 ilgisiz `(reg, val)` çifti loga karışıyordu (`88/102` = %86-87). İki APU logu şarkı başlangıcına (`filtre=2` -> `reg 0x13 = 2`, jukebox kare 6 / oyun kare 25) hizalandığında 230 kare boyunca **2011/2011 APU yazımı %100 birebir eşleşiyor**. Testte eşik yerine tam sıralı eşitlik (`jb_seq == gm_seq`) doğrulaması kondu.
- **Ekran düzeni düzeltmesi (`sw/games/launcher/main.c`)**: `mb_draw_list()` her çizimde satır 4..22 sütun 1..22'yi sildiği için satır 22'deki `"A CAL  B DUR  OKLAR SEC"` ipucunun başını silip yalnızca `"SEC"` bırakıyordu. Yalnızca liste satırları (6..20 çift satırlar, sütun 1..21) temizlenip `(1, 4)` (`^`) ve `(1, 22)` (`V`) ayrı güncellendi. `sw/build/shots/launcher_muzik_oyun.png` ile görsel olarak doğrulandı: satırlar okunaklı, aralarda boş satır var, panel taşması yok, ipucu satırı tam.

## Test sonuçları
- `make -C sw test T=launcher,muzik`: **58 PASS, 0 FAIL** (`all software tests passed`).
  - `launcher` bölümü: 40 PASS (jukebox 43 şarkı / 7 oyun, `TILSIM: BASLIK` 2011/2011 birebir APU eşleşmesi, kanal göstergeleri).
  - `muzik` bölümü: 18 PASS.

## Boyutlar (`python3 tools/sizes.py` & `tools/cartfill.py`)
```
oyun       yükleme   ikili  boş yer     kod    veri BSS (RAM) zero page
blok       $9000     19336     1144   15407    3889      1204        32
fitil      $9000     19774      706   13726    6008      1214        32
koridor    $0400     30246     1498   16321   13885      3837        74
kristal    $0400     25967     5777   21938    3989      1713        32
launcher   $0400     27919     3825   24192    3687      2197        32
olimpiyat  $0400     25983     5761   23541    2402      1579        32
tilsim     $0400     25601     6143   22744    2817      1554        32
yildiz     $0400     31000      744   28346    2614      1983        32
```
- `game_launcher.bin`: 27919 bayt (`$0400`, 3825 boş); `.ek`: 9757 bayt; `.dat`: 12845 bayt.
- Launcher BSS: 2197 bayt (`$0895`, `$9895` -> `$9A00` jukebox tamponunun altında, C yığını `$AC00`'ün altında).
- Kartuş: 8 giriş, 185337 / 262144 bayt dolu, 76807 bayt (75 KB) boş.

## Kalanlar / Sonraki adımlar
- **Doruk ve Altın Kanca eklendiğinde tek satırlık değişiklik**: `sw/Makefile` satır 134'teki `JUKEBOX` satırının sonuna `DORUK=doruk KANCA=kanca` (Altın Kanca'nın `sw/games/<ad>` klasör adıyla) eklemek yeterli:
  ```makefile
  JUKEBOX = KRISTAL=kristal BLOK=blok TILSIM=tilsim YILDIZ=yildiz FITIL=fitil OLIMPIYAT=olimpiyat KORIDOR=koridor DORUK=doruk KANCA=kanca
  ```
  (Doruk müziği ~3.5 KB, tampon 4 KB (`--max 0x1000`); eklenince `sw/tests/test_sw.py`'deki `lv(k, "jb_n") == 43` sayısı yeni toplam şarkı sayısına güncellenir.)
- **Birleşme**: `faz6-doruk`'taki `mkcart`/`emu6502`/`load_low` değişiklikleri birebir aynı, git çakışmaz.
- **Belge**: README 5.2 müzik kutusu ekran görüntüsü istenirse `sw/build/shots/launcher_muzik_oyun.png` ile güncellenebilir.
