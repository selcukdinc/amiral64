# Amiral 64

Digilent Nexys 4 DDR kartı için 6502 işlemcili bir oyun konsolu. Tamamı VHDL ile yazıldı ve macOS'ta
VivadoMac'in açık kaynak akışıyla (GHDL, yosys, nextpnr-xilinx, openFPGALoader) derleniyor. İçinde T65 işlemci,
karo ve sprite tabanlı bir görüntü birimi (PPU), beş kanallı bir ses birimi (APU v2: iki kare, üçgen, gürültü ve dalga), klavye, dört NES/SNES kolu,
UART, animasyonlu bir açılış ve oyun seçme ekranı (launcher) ve kartuşta dokuz oyun var.

Bu belge, projeyi ilk kez karta yükleyecek ve test edecek kişi için yazıldı: her adımda ne yapacağını ve
karşısına ne çıkacağını anlatıyor.

> Durum: Simülasyonda ve emülatörde test edildi, gerçek kartta da çalıştırıldı: klavyeyle kullanıldı ve Fitil Arenası
> canlı oynandı. Beklenenden farklı bir şey görürsen "Sorun giderme" bölümüne bak ve gördüğünü not al.

**Sunum ve video:** proje sunumu [`docs/sunum/AMIRAL64_sunum.pptx`](docs/sunum/AMIRAL64_sunum.pptx), anlatım videosu
[YouTube'da](https://www.youtube.com/watch?v=uUjyDU-w4VA) (Selçuk Dinç ve Kerem Yağız Acar).

---

## 1. Gerekenler

**Donanım**

| Parça | Not |
| --- | --- |
| Digilent Nexys 4 DDR (veya Nexys A7-100T) | |
| Micro-USB kablo | Kartın **PROG/UART** yazan USB portuna. Hem programlama hem UART bu kablodan geçer |
| VGA kablo ve VGA girişli monitör | Görüntü 640x480 @ 60 Hz |
| USB klavye (isteğe bağlı) | Kartın **USB HOST** portuna. Hub kullanılamaz |
| Kulaklık veya aktif hoparlör (isteğe bağlı) | 3,5 mm ses çıkışı. **Sesi kısık başlat** |
| NES/SNES kolları (isteğe bağlı) | Pmod JA'ya bağlanır, ayrıntı 7. bölümde |

**Yazılım (Mac)**

- VivadoMac (ayrı bir proje; uygulamayı `/Applications` altına koy ya da testler için `VIVADOMAC_BIN`'i
  `VivadoMac.app/Contents/MacOS/VivadoMac` yoluna ayarla).
- cc65: `brew install cc65` (6502 derleyicisi; VivadoMac'in `Scripts/install_toolchain.sh` betiği de kuruyor).
- Python 3 (macOS'ta zaten var).

---

## 2. Projeyi derlemek

Terminalde `amiral64` klasöründe:

```sh
make -C sw
```

Bu komut boot ROM'u, launcher'ı, dokuz oyunu ve kartuşu (384 KB) derler. Bitince `sw/build/` klasöründe
`boot.mem`, `cart_00.mem` … `cart_5f.mem` (96 blok) ve `cart.bin` dosyaları olur. "Warning: 'sprites_data' is defined but never used" gibi
uyarılar normaldir.

> `sw/build/` altındaki `.mem` dosyaları (ROM ve kartuş görüntüleri) depoda hazır geliyor. Oyunları
> değiştirmeyeceksen cc65 kurmadan ve `make` çalıştırmadan doğrudan projeyi oluşturabilirsin. `.bin` dosyaları
> (emülatör ve testler bunları okur) depoda yok, onlar için `make -C sw` gerekir.

Sonra VivadoMac projesini oluştur:

```sh
cd vivado
/Applications/VivadoMac.app/Contents/MacOS/VivadoMac -mode batch -source create_project.tcl
```

Çıktının sonunda `# Batch run finished` yazar ve `vivado/konsol/konsol.xpr` oluşur.

> **`.xpr` dosyası depoda yok**, her bilgisayarda bu betikle oluşturulur (içinde o bilgisayara özel yollar
> olur). Sonraki açılışlarda doğrudan `vivado/konsol/konsol.xpr`'yi aç.
>
> **Xilinx Vivado ile (Windows/Linux):** Vivado'yu aç, alttaki **Tcl Console**'a sırayla yaz
> (yolda `\` değil `/` kullan):
>
> ```tcl
> cd C:/yol/amiral64/vivado
> source create_project.tcl
> ```
>
> Proje açılır, sonra **Generate Bitstream**. Digilent'in board dosyaları gerekmez: proje yalnızca
> `xc7a100tcsg324-1` parçasını kullanır, pinler `constr/nexys4ddr.xdc`'den gelir.
>
> **"XML ... encoding not supported" hatası:** Depodaki dosyaların hepsi ASCII; bu hata Vivado'nun kendi
> XML dosyalarından (`.xpr` ve iç dosyaları) gelir ve Türkçe ortamda çıkar:
> 1. **Yolda Türkçe karakter ya da boşluk olmasın.** `C:\Users\Şükrü\Masaüstü\amiral64` veya OneDrive altı
>    olmaz. Depoyu `C:/fpga/amiral64` gibi bir yere klonla. Windows kullanıcı adı Türkçe karakterliyse
>    Vivado'nun geçici klasörü de bozulur: Tcl Console'dan önce `set ::env(TEMP) C:/fpga/tmp` ya da
>    Windows'ta `TEMP`/`TMP` ortam değişkenlerini `C:\fpga\tmp` yap.
> 2. **Sistem dili Türkçe ise** (Türkçe'deki i/İ dönüşümü XML parser'larını bozar): Ayarlar > Saat ve Dil >
>    Bölge > **Yönetimsel dil ayarları > Sistem yerel ayarını değiştir** → *İngilizce (ABD)*, bilgisayarı
>    yeniden başlat. Linux'ta Vivado'yu `LC_ALL=en_US.UTF-8 vivado` ile başlat.
> 3. Yarım kalan `vivado/konsol/` klasörünü sil, Vivado'yu yeniden aç ve `source create_project.tcl`'i tekrar çalıştır.

> `boot.mem` ya da `cart_00.mem` yoksa (örneğin `make -C sw clean` çalıştırdıysan) sentez hata verir; `make -C sw` bunları yeniden üretir.
> Oyunlarda bir şey değiştirdiğinde önce `make -C sw`, sonra yeniden bitstream.

---

## 3. Bitstream üretmek

1. VivadoMac'i aç ve **File > Open Project...** ile `vivado/konsol/konsol.xpr` dosyasını aç.
2. Soldaki **Flow Navigator**'da **Generate Bitstream**'e tıkla. Sentez, yerleştirme ve bitstream sırayla
   çalışır. Toplam 3–4 dakika sürer, durum çubuğunda hangi adımda olduğu görünür.
3. **Messages** sekmesinde birkaç sarı uyarı göreceksin. Bunlar normal:
   - `no assignment for offsets 8:15 of signal "ABC"` (ayrıca `"X"` ve `"Y"`) ve
     `comparing non-numeric vector is unexpected`: T65 işlemci çekirdeğinin kendi kodundan gelir, zararsızdır.
   - `Synthesis finished: yaklaşık 3800 LUTs` bilgisi (son ölçüm 3.787).
4. Bitince "Bitstream Generation successfully completed." yazan bir pencere açılır. **Open Hardware Manager and program the
   device** seçeneğiyle devam edebilirsin.

Bitstream dosyası: `vivado/konsol/konsol.runs/impl_1/konsol_top.bit`.

Zamanlama raporu (**Report Timing Summary**) `clk` saati için 25 MHz hedefte yaklaşık 49 MHz Fmax (son ölçüm 48,8) ve pozitif
WNS göstermeli.

---

## 4. Kartı hazırlamak ve programlamak

1. **JP1 (MODE) jumper'ı**: Bu adım için konumu önemli değil. JTAG ile programlama her konumda çalışır.
   (Yalnızca 8. bölümdeki "flash'tan açılış" için QSPI'de olmalı.)
2. **JP3 (POWER SELECT)**: USB'de dursun.
3. VGA kablosunu, varsa klavyeyi ve kulaklığı tak. USB kabloyu **PROG/UART** portuna takıp güç anahtarını
   (SW16, kartın köşesindeki POWER) aç. Kırmızı güç LED'i yanar.
4. VivadoMac'te **Open Hardware Manager > Open Target**'a tıkla. Hardware penceresinde `xc7a100t_0` cihazı
   görünmeli.
5. **Program Device**'a tıkla. Açılan pencerede bitstream yolu dolu gelir. "Program configuration memory" kutusu
   **boş** kalsın. **Program** de. Yaklaşık 2 saniye sürer, sonunda Messages'ta `Device programmed with
   konsol_top.bit` yazar.

Bu yükleme, kartın gücü kesilene kadar kalır.

---

## 5. Açılışta karşına çıkacaklar

### 5.1 Açılış animasyonu (ilk 8 saniye)

Boot ROM, kartuşun ilk kaydı olan **launcher**'ı yükleyip başlatır (yarım saniyeden kısa sürer). Launcher kart
ilk açıldığında bir kez gösteri yapar:

![Açılış](docs/17_acilis.png)

- Gece denizinde bir fener ışığı karanlığı tarar; ışık dümen ve çapa amblemini ve **AMIRAL 64** harflerini
  tek tek aydınlatır.
- Beyaz bir parlamayla birlikte beş kanallı bir fanfar çalar. Altın renkli **AMIRAL OYUN EVI** ve altında
  **UC KANAL AZDI, BES KANAL!** yazısı harf harf belirir.
- **A** ya da **Start** (klavyede **Shift** / **Space** / **Enter**) animasyonu atlar. Bir oyundan dönünce açılış
  tekrar edilmez, doğrudan seçme ekranı gelir.
- 7-segment göstergede sekiz tane `0` yanar. LED'ler sönüktür. Bunlar normal.

### 5.2 Ana ekran: dört sekme

Açılıştan sonra ekranın üstünde dört sekme durur: **OYUNLAR**, **MUZIK KUTUSU**, **KOLLAR**, **HAKKINDA**.
**Select** (klavyede **Tab**) bir sonraki sekmeye geçer; **B** (Ctrl) oyunlar sekmesine döner.

#### OYUNLAR

![Launcher](docs/08_launcher.png)

- Üst satırda **AMIRAL 64**, sağda oyunların nereden okunduğu (**BRAM** ya da flash için **FLASH**, 8. bölüm),
  kaçıncı oyunda olduğun ve oyun sayısı (`02/09`).
- Ortada seçili oyunun adı büyük harflerle, altında oyuncu sayısı ve türü, iki satırlık açıklaması ve o oyunun
  **REKOR**'u (oyunu en çok puanla bitirenin üç harfli adıyla). Yeni eklenen oyunlarda **YENI!** damgası durur.
- Altta oyunların resimli kartları yan yana durur; seçili kartın çerçevesi parlar. Seçim değişince şerit
  yumuşakça kayar, başlık yeniden belirir. Kartuşta dokuz oyun vardır: **Kristal Ocak**, **Blok Yağmuru**,
  **Tılsım**, **Yıldız Muhafızı**, **Fitil Arenası**, **Mahalle Olimpiyatı**, **Koridor 64**,
  **Doruk'un Yolculuğu** ve **Altın Kanca**.

**Gezinmek:** sol/sağ (ya da yukarı/aşağı): kartın butonları, klavyede A/D, W/S ya da ok tuşları, NES kolu.
Her adımda kısa bir ses gelir. **Oynamak:** **A** ya da **Start** (BTNC, Sol Shift, Space, Enter). Ekran kararır,
`YUKLENIYOR` yazar ve oyun başlar. Dizinde launcher'dan başka en çok 15 oyuna yer var. Kartuşta ise şu an yaklaşık 123 KB boş yer kalıyor ve sıkıştırılmış bir oyun ortalama 24 KB tuttuğu için yaklaşık 5 oyun daha sığar (`make -C sw hizli` doluluğu yazdırır).

**Gösteri kipi:** 30 saniye hiçbir tuşa basmazsan ekran gösteriye geçer: önce açılış, sonra her oyunun kartı sırayla
görünür; üstte `GOSTERI KIPI - BIR TUSA BAS` yazar. Herhangi bir tuş seçme ekranına döndürür.

**Her oyundan geri dönüş:** klavyede **Esc**, kolda **Select + Start** birlikte. Seçme ekranı animasyonsuz
gelir ve son oynanan oyun seçili durur. Kartın kırmızı **CPU RESET** butonu da aynı yere döner.

#### MUZIK KUTUSU

![Müzik kutusu](docs/18_muzik_kutusu.png)

Konsolun müziklerini dinleten bir liste. Önce launcher'ın kendi parçaları ve ses efektleri gelir (açılış fanfarı,
menü teması, deniz şarkısı, zafer marşı; seçim, başlama, yazı tıkı, patlama, toplama, düşme, kazanma, kaybetme, tık).
Sonra **her oyunun şarkıları** oyun adıyla gruplu sıralanır (`KRISTAL: BASLIK`, `TILSIM: PAZAR`, `YILDIZ: BOSS`...).
Oyunların müziği kartuşta ayrıca durur; bir şarkı seçilince kartuştan okunup çalınır (ilk çalışta bir an sürer).
Listede sekiz satır görünür, **yukarı/aşağı** gezer (baştan sona ve sondan başa sarar), **A** çalar, **B** durdurur.
Sağda beş kanalın (**K1**, **K2** kare dalgalar, **UC** üçgen, **GU** gürültü, **DA** dalga) o an ne kadar yüksek
çaldığını gösteren çubuklar oynar.

#### KOLLAR

![Kollar](docs/19_kollar.png)

Dört kolun ve klavyenin canlı testi: basılan her düğme (yön, A, B, Select, Start) ekranda yanar, klavyede basılan tuş
kendi adıyla (W A S D, ok tuşları, Shift, Ctrl, Space, Enter, Tab, Backspace) aydınlanır. Kolların ya da
klavyenin çalışıp çalışmadığını oyuna girmeden buradan anlarsın.

#### HAKKINDA

![Hakkında](docs/20_hakkinda.png)

Konsolun özellikleri (işlemci, bellek, ekran, ses, kollar, kartuş) ve altta kayan bir yazıyla ekibin adı.

**Eski metin menüsü ve UART monitörü:** Açılışta (ya da CPU RESET'e basarken) **Select**'i (Tab) basılı tut: boot
ROM'un kendi menüsü ve logosu gelir; burada kartuştaki her şey listelenir ve UART monitörü (5.3) çalışır.

![Boot ROM menüsü](docs/02_menu.png)

### 5.3 UART (isteğe bağlı ama ilk testte çok faydalı)

VivadoMac'in alt panelindeki **Serial Terminal** sekmesini aç. Portu `/dev/cu.usbserial-…` ile biten
(genelde ikincisi, sonu `1` olan), hızı **115200** seç, **Connect** de. Sonra kartın **CPU RESET** butonuna bas.
Şunu görmelisin:

```
AMIRAL 64 BOOT ROM
K65>
```

Bu yazı geliyorsa işlemci, ROM ve UART çalışıyor demektir; ekran gelmese bile sorunun VGA tarafında olduğunu
gösterir. Kartuştan her yükleme (önce launcher, sonra seçilen oyun) `LOADING` yazar.

Boot ROM menüsündeyken (Select ile açılış, 5.2) basit bir monitör komut alır (yazdıkça ekrana yansır, Enter ile çalışır):

| Komut | Ne yapar | Örnek |
| --- | --- | --- |
| `?` | Komut listesini yazar | `?` |
| `D adres` | O adresten 16 baytı onaltılık gösterir | `D E000` |
| `W adres değer` | Bir bayt yazar, `OK` döner | `W 8406 FF` (alttaki 8 LED yanar) |
| `G adres` | O adrese atlar | `G E000` (yeniden başlatır) |

---

## 6. Oyunlar

Her oyunda bir başlık ekranı çıkar, **Space** ya da **Enter** (kolda A / Start) ile başlar. Oyun içinde **Space**
duraklatır. Ekranlardaki yazılar artık kol harfleri yerine klavye tuşlarının adlarını gösterir (**Shift** = A,
**Ctrl** = B, **Tab** = Select, **Space/Enter** = Start). Tüm tuşların listesi: [TUSLAR.md](TUSLAR.md).
**Oyundan çıkmak:** klavyede **Esc**, kolda **Select + Start** her oyunda seçme ekranına döner. Puan oyunun üst satırında ve 7-segment göstergenin sağ dört hanesinde görünür.

### Blok Yağmuru (1 oyuncu)

![Blok Yağmuru](docs/09_blok.png)

Yukarıdan düşen dört kareli yedi çeşit parçayı 10 x 20'lik kuyuya yerleştir; dolan sıralar parlayıp silinir,
üsttekiler aşağı iner. Başlık ekranında başlangıç seviyesini sol/sağ ile seç (0–9).

- Sol/sağ: kaydır (basılı tutunca hızlanır). **Aşağı**: hızlı düşür (her sıra 1 puan). **Yukarı**: anında bırak
  (sıra başına 2 puan).
- **X** ya da **Shift**: sağa, **Z** ya da **Ctrl**: sola döndür (duvara yakınken parça biraz kayarak döner;
  kolda A / B). **Select** (ya da **C**): parçayı "TUT" kutusuna koy /
  oradakini al (her parçada bir kez). Select bırakıldığında çalışır, böylece Select + Start çıkışla karışmaz.
- **Start** ortak duraklatma menüsünü açar (**DEVAM**, **YENIDEN BASLA**, **MENUYE DON**); **Esc** ya da kolda
  **Select + Start** doğrudan seçme ekranına döner.
- Kesik çizgili **hayalet** parça, parçanın nereye ineceğini gösterir. Sağda sıradaki üç parça görünür.
  Parçalar yedili karışık torbalardan gelir, bu yüzden hiçbir parça çok uzun süre gelmeden kalmaz.
- Puan: 1 sıra 100, 2 sıra 300, 3 sıra 500, 4 sıra (**DORTLU!**, ekran sarsılır ve büyük harflerle kutlama çıkar)
  800, hepsi (seviye + 1) ile çarpılır. Her 10 sırada seviye artar (**SEVIYE!** kutlaması), parçalar ve arka
  plandaki melodi hızlanır.
- Başlık ekranında **rekor tablosu** durur; 20 saniye tuşa basmazsan yapay oyunculu **demo kipi** başlar (bir tuşa
  basınca başlığa döner). Parçalar tepeye dayanınca **OYUN BITTI**; puanın ilk üçe girerse üç harfli adını yazarsın.
  Ekran geçişleri kısa solmalarla yapılır.

### Tılsım (1 oyuncu, kart oyunu)

![Tılsım](docs/11_tilsim.png)

Poker elleriyle oynanan, her koşunun farklı geçtiği bir kart oyunu: **kapıyı seç, eli oyna, altını kazan, pazardan
alışveriş yap**. Her koşunun dört harfli bir **tohumu** var (ör. `GRDT`): aynı tohum aynı kartları, aynı pazarları ve
aynı bekçileri getirir. Arkadaşına tohumu söyle, aynı koşuyu o da denesin.

- **Başlık ekranı:** yukarı/aşağı ile satır seç. **DESTE** satırında sol/sağ ile deste:
  *KLASİK* (52 kart), *KOR* (ATEŞ jokeriyle başlar), *KISA* (2-3-4 yok, 40 kart: kent ve ful kolay),
  *ALTIN* (+6 altın, faiz sınırı 10), *İKİZ* (yalnız kupa ve maça, ikişer: renk kolay). Her destenin kart
  arkası farklı renkte. **TOHUM** satırında sol/sağ harf seçer, A harfi bir ileri, B bir geri alır. **BASLA**
  gösterilen tohumla, **YENI TOHUMLA BASLA** rastgele bir tohumla başlatır.

![Tılsım başlık ve deste](docs/12_tilsim_baslik.png)

- **Başlangıç jokeri:** ilk kapıdan önce üç jokerden birini bedava seçersin (**JOKER SEC**), böylece joker şeridi ilk
  elde boş kalmaz. KOR destesi bunu atlar, ATEŞ'le başlar.

![Başlangıç jokeri](docs/26_tilsim_baslangic.png)

- **Yol:** 8 durak, her durakta üç kapı: **KÜÇÜK KAPI**, **BÜYÜK KAPI** ve **BEKÇİ**. Bekçinin bir laneti
  vardır (ör. *SESSİZ*: atış yok, *SOLUK*: bir renk çip vermez, *YARIM*: çarpan yarıya iner).
  Her kapıdan önce **kapı seçimi** ekranı gelir: üç kapının hedefi ve ödülü, bekçinin laneti ve **el seviyeleri**
  tablosu. **A** kapıya girer; küçük ve büyük kapıda **B** kapıyı **atlar** ve yazılı **etiketi** verir
  (+10 altın, bir el türüne parşömen, pazarda 3 bedava yenileme, pazarda yarı fiyat, sonraki kapıda +1 el ya
  da hediye joker). Atlanan kapının altını ve pazarı yoktur.

![Tılsım kapı seçimi](docs/13_tilsim_harita.png)

- **El:** solda sabit bir bilgi paneli (**HEDEF**, **SKOR**, kalan **EL** ve **ATIS**, **ALTIN**), sağ üstte
  **JOKERLER** şeridi, ortada büyük **ÇİP x ÇARPAN** kutuları, altta 8 kart (vale, kız ve papazın kendi portreleri
  var). Sol/sağ ile kartı seç, **A** ile işaretle (en çok 5). **Start** işaretlileri **OYNA**r, **Select**
  (bırakınca) onları **AT**ar ve yerine yenisini çeker. Her kapıda 4 el ve 3 atış hakkı var. **B** sıralamayı
  değiştirir (sayıya / renge göre). **Aşağı** desteyi açar: hangi kartların çekilmeyi beklediğini renk ve sayıya
  göre bir ızgarada görürsün.

![Tılsım destesi](docs/28_tilsim_deste.png)

- **Puan = ÇİP x ÇARPAN.** Elin türü (yüksek kart, çift, iki çift, üçlü, kent, renk, ful, kare, kent renk)
  bir taban çip ve çarpan verir; elin parçası olan her kart kendi değeri kadar çip ekler (2–10 kendi sayısı,
  J Q K 10, As 11). Puanlama adım adım gösterilir: sayılan kartlar yukarı zıplar, üstlerinde sayılar uçuşur, artan
  bir "tık" sesi çalar. **A**'yı basılı tutmak hızlandırır.
- **Jokerler** (en çok 5, üst şeritte, 32 çeşit): çarpan ekleyen, çip ekleyen ya da çarpanı katlayan kartlar.
  Nadir olanların çerçevesi altın renktir. Puanlamada jokerler **soldan sağa** çalışır: etki eden kart sağa sola
  sallanır, altında ne yaptığı yazar (`+4 CARPAN`, `X2 CARPAN`, `+30 CIP`). Sıra önemlidir: *ILK* yalnız birinci
  yerde, *SON* yalnız sonuncu yerde çarpar; *KOPYA* sağındaki jokerin etkisini tekrarlar. Bazıları büyür
  (*FİDAN*: her çiftli elde kalıcı +1 çarpan; *YANKI*: her kapıda biraz daha). **Yukarı** ile jokerlere geçip
  açıklamalarını okuyabilir, **sol/sağ** ile gezebilirsin.
- **Kazanç:** kapıyı geçince altın bir döküm ekranında satır satır sayılır (tık sesiyle): **KAPI ODULU**,
  **KALAN EL** (her biri +1), **FAIZ** (her 5 altın için +1, sınırlı), **JOKER** (para veren jokerler) ve **TOPLAM**.

![Kazanç dökümü](docs/29_tilsim_kazanc.png)

- **Pazar:** her kapıdan sonra açılır. İki joker ve üçüncü yerde bir **paket** ya da bir **kupon** satılır.
  **A** al, **Select** yenile (her seferinde pahalanır), **Yukarı** sonra **A** bir jokeri yarı fiyatına sat,
  **Start** devam.
  - **Parşömen paketi:** üç el türü çıkar, birini seç, o elin seviyesi bir artar.
  - **Kart paketi:** üç geliştirilmiş kart çıkar, birini seç, kart desteye kalıcı olarak eklenir:
    **ALTIN** (puanlarken +30 çip ve +1 altın), **CAM** (x2 çarpan, ama dört seferde bir kırılıp desteden gider),
    **TAŞ** (sayısı ve rengi yok, +50 çip, elde hep sayılır), **ÇELİK** (elinde kalırsa x1,5 çarpan).
    Geliştirilmiş kartların üst kenarında küçük bir simge durur.
  - **Kupon:** kalıcı bir iyileştirme: **+1 EL**, **+1 ATIS** ya da **+2 ALTIN** her kapıda.
  Paketlerde **sol/sağ** gezer, **Shift** seçer, **Tab** (Select) paketi seçmeden geçer.

![Tılsım pazarı](docs/10_tilsim_pazar.png)
![Tılsım paketi](docs/27_tilsim_paket.png)

- 4 elde hedefe ulaşamazsan **TILSIM BOZULDU**: ulaştığın durak, koşunun en iyi eli ve başa dönüş. 8. durağın
  bekçisini geçersen **TILSIM KIRILDI!** ve hedefler katlanarak sonsuz devam eder.
- Ekranlar arasında kısa solmalar var; bu yüzden her ekran yeni açılırken ufak bir an kararır.

### Kristal Ocak (1 oyuncu)

![Kristal Ocak](docs/03_kristal.png)

Madende toprağı kazarak ilerle, kristalleri topla ve açılan kapıdan çık. Gereken sayıda kristal toplanınca
kapı kayarak açılır ve ışığı yanıp söner. Kayalar ve kristaller boşluğa düşer, yuvarlak şeylerin üstünden yana
yuvarlanır. Düşmeden önce bir adım sallanırlar, ama **düşen bir kaya seni ezer**. Kayaları yana itebilirsin
(arkası boşsa).

Üç ocak, her birinde üç bölüm var:

| Ocak | Bölüm | Öne çıkan |
| --- | --- | --- |
| Toprak Ocak | 1-1 İlk Kazı, 1-2 Kaya Yolu, 1-3 Çatlak Tavan | Kazmak, kayayı kapıdan itmek, kayayı çatlak duvara düşürüp kırmak |
| Buz Mağarası | 2-1 Dinamit, 2-2 Grizu, 2-3 Maden Arabası | Dinamitle kaya kapıyı açmak, grizuyu patlatmak, raydaki arabadan kaçmak |
| Lav Derinliği | 3-1 Karanlık, 3-2 Kör Duman, 3-3 Son Ocak | Fenerle karanlıkta yol bulmak, sonra hepsi bir arada |

- **Çatlak duvar:** Üstüne düşen kaya duvarı kırar, kaya da içinden düşer.
- **Dinamit:** Yerden toplanır, kaç tane olduğu üst satırda görünür. B + yön ile boş bir hücreye konur, fitil
  üç adım yanar. 3x3 alanı patlatır: toprak, kaya ve çatlak duvar gider; çelik duvar, kapı ve kristaller kalır.
  Yakındaki başka bir dinamit de patlar. Patlamada kalırsan ölürsün.
- **Grizu:** Bazı toprakların içinde gaz vardır, dikkatli bakan biraz farklı renkte olduğunu görür. Kazınca gaz
  dört adım yayılır, sonra dinamit gibi patlar.
- **Maden arabası:** Rayda gider gelir, önündeki kayayı iter, önünde durursan seni ezer, üstüne binilmez.
  Üstüne bir kaya düşerse durur.
- **Karanlık ve fener:** Lav Derinliği karanlıktır. Fener çevredeki yaklaşık üç hücreyi aydınlatır, uzakta
  yalnızca kristaller hafifçe parlar. Fenerin yağı zamanla azalır ve ışık daralır; yerdeki yağ şişeleri feneri
  doldurur.

Ekranlar:
- **Başlık:** Bir süre beklenirse 1-1'i kendi kendine oynayan bir demo başlar.
- **Ocak seç:** Açılmış bölümler, en iyi yıldızlar ve rekor burada görünür.

  ![Ocak seç](docs/16_kristal_secim.png)
- **Bölüm kartı:** Bölümün adı, hedefi, süresi ve yeni öğesinin tek satırlık tanıtımı.
- **Bölüm sonu:** Kalan süre puana eklenir. 1–3 yıldız verilir: biri kapıdan çıktığın için, biri bütün
  kristalleri topladıysan, biri hiç ölmediysen.
- **Duraklat menüsü:** Devam, Yeniden başla (bir can gider), Menüye dön. **Esc** ya da **Select + Start** da
  doğrudan seçme ekranına döner.

Açılmış bölümler ve yıldızlar RAM'de `$02E8` adresinde tutulur, kart açık kaldıkça kalır. Oyun sonunda toplam puan
ilk üçe girerse ortak rekor tablosuna üç harfli adınla kaydedilir. Ana ekranlar arasında kısa solmalar vardır.

![Karanlıkta fener](docs/15_kristal_karanlik.png)

Tuşlar:
- Yön: kaz, yürü. Basılı tutunca yürümeye devam eder; erken basılan tuş kaybolmaz.
- **B + yön:** Yerinden kıpırdamadan kaz ya da topla. Boş hücreye basarsan dinamit koyar.
- **A basılı tut:** Takıldığında bölümü baştan başlatır (bir can gider).
- Start: duraklat.

Harita ekrandan geniştir ve kahraman ilerledikçe kayar. Üst satır yerinde durur: ekranın ortasında yatay
kaydırma PPU'nun raster kesmesiyle değiştirilir.

Bölümler `sw/games/kristal/levels/*.txt` dosyalarındadır. `tools/kristal_sim.py` oyunun kurallarının Python
modelidir. Her bölümün rotasını hamlelere çevirir, testler de her bölümü emülatörde bu hamlelerle sonuna kadar
oynar.

### Yıldız Muhafızı (1 oyuncu)

![Yıldız Muhafızı](docs/04_yildiz.png)

Yıldızların arasında sağa doğru uçan bir uzay atıcısı. Dört sektörü temizle, her sektörün sonunda bir
**boss**'u yen. Başlık ekranında oyunun adı, tuşlar ve **REKOR TABLOSU** durur; **Space / Enter** başlatır ve
oyunun kısa hikâyesi daktilo gibi yazılır: Ana Gemi dört sektörü işgal etti, son umut sensin.

![Yıldız Muhafızı başlık](docs/21_yildiz_baslik.png)

- **Yön tuşları**: gemi. **Shift (A)**: ateş (basılı tutunca seri atar). **Ctrl (B)**: akıllı bomba (ekranı
  temizler). **Space / Enter**: duraklat.
- **Sektörler:** *ASTEROİT KUŞAĞI*, *MOR BULUTSU*, *MADEN İSTASYONU* ve *ANA GEMİ*. Her sektörün kendi rengi,
  arka planı ve müziği var; her biri bir sektör kartıyla açılır ve **dört dalga** düşman sırasından sonra boss'la biter.
  Dalgalar sıra, V, sütun, yılan, sinüs ve kıskaç dizilişleriyle gelir; sekiz düşman türü var (daireler, oklar,
  mayınlar, kamikazeler, taretler, kalkanlılar, kayalar...). Bossların sırayla adları *TAŞ DEV*, *HAYALET*,
  *MADENCİ* ve *ANA GEMİ*: her birinin bir **zayıf noktası**, bir can çubuğu ve iki ya da üç evresi (her evrede
  yeni bir mermi deseni) var.
- **Güçlendirmeler** (düşmanlardan düşer): **silah** (tek, çift, üçlü yelpaze, delici lazer), **hız** (iki
  seviye), **kalkan** (bir vuruşu karşılar), **uydu** (yanında giden en çok iki yardımcı, onlar da ateş eder) ve
  **akıllı bomba** (en çok 5). Vurulunca gemi bir süre yanıp söner (bu sürede hasar almaz) ve silahın bir seviye düşer.
- **Zincir:** düşmanları peş peşe vurdukça çarpan artar (`X1` ... `X8`); bir süre hiç vurmazsan sıfırlanır.
- Üst satır: `PUAN`, `SEKTOR` ve `DALGA`, `GEMI` (can), bomba sayısı, zincir ve silah seviyesi.
- Her sektörden sonra **SEKTOR TAMAM** ekranı: isabet oranı, toplanan güç, boss süresi ve puan.

![Sektör sonu](docs/22_yildiz_sonuc.png)

- Üç canın var. Hepsi gidince **OYUN BITTI**: iki **devam hakkın** varsa **Shift** o sektörü yeniden başlatır.
  Dördüncü boss'u yenersen **ZAFER!** ve final yazısı gelir. Puanın ilk üçe girerse **REKOR TABLOSU**'nda üç
  harfli adını girersin (yukarı/aşağı harf, **Shift** ya da sağ ile sonraki harf, **Ctrl** ya da sol ile geri).

### Fitil Arenası (2–4 oyuncu)

![Fitil Arenası](docs/05_fitil.png)

Kurulum ekranında **yukarı/aşağı** ile satır seç, **sol/sağ** ile **OYUNCU SAYISI**'nı (2–4) ve **TUR SAYISI**'nı
(3 ya da 5 galibiyet) ayarla; **Space** ya da **Enter** ile başlat. Her oyuncu kendi kolunu kullanır; 1. ve 2. oyuncu
klavyeyi kullanabilir. Oyuncular kırmızı, mavi, yeşil ve sarı. Kurulum ekranının altında oyuncu başına toplam
galibiyetlerin **GALIBIYET REKORU** (`KIR`, `MAV`, `YES`, `SAR`) görünür ve kart açık kaldıkça saklanır.

| | Yürü | Bomba |
| --- | --- | --- |
| 1. oyuncu (kırmızı) | **W A S D** | **Sol Shift** (ya da Sol Ctrl) |
| 2. oyuncu (mavi) | **Ok tuşları** | **Sağ Shift** (ya da Sağ Ctrl) |
| 3.–4. oyuncu | NES/SNES kolu | A (ya da B) |

- Bomba yaklaşık 2,5 saniye sonra artı şeklinde patlar; fitili kısaldıkça daha hızlı "nefes alır". Alevler
  yönlüdür (uçları yuvarlak), kesiştikleri yerde artı olur. Sandıkları kırar; sandıktan bazen güç çıkar:
  mor rozetler — **bomba** (aynı anda bir bomba fazla), **alev** (menzil +1), **şimşek** (hız).
- Alevin içinde kalan elenir ve hayalet olup yukarı süzülür. Bombalar birbirini patlatabilir.
- Son ayakta kalan turu alır; seçilen tur sayısına (3 ya da 5) ulaşan maçı alır. Üst satırda tur ve her oyuncunun
  kafası ile kazandığı turlar (yıldızlar), 7-segment göstergede de skor görünür. Maçı kazanan büyük yazıyla ilan edilir.
- **Space / Enter** ortak duraklatma menüsünü açar (**DEVAM**, **YENIDEN BASLA**, **MENUYE DON**); **Esc** ya da
  **Select + Start** seçme ekranına döner. Ekran geçişleri kısa solmalarla yapılır.
- Arena çevresindeki tuğla duvardan hiçbir şekilde çıkılamaz (oyun, sınır hücrelerini her zaman duvar sayar).

### Mahalle Olimpiyatı (1–4 oyuncu)

![Mahalle Olimpiyatı](docs/06_olimpiyat.png)

Mahalle stadında altı yarışma: kırmızı, mavi, yeşil ve sarı atletlerle oynanan bir parti oyunu. Tribünde
kalabalık, arkada evler, kenarda bayraklar var.

- **Başlık ekranı:** **sol/sağ** oyuncu sayısı (1–4), **yukarı/aşağı** zorluk (KOLAY, NORMAL, ZOR; yalnız tek
  oyuncuda geçerli), **Shift** başlatır. Altta oyunun tuşları ve **rekor tablosu** görünür.

![Başlık](docs/23_olimpiyat_baslik.png)

- **Tek oyuncu:** boş şeritleri bilgisayar koşucuları (`RAKIP`) doldurur. 2–4 oyuncuda herkes kendi tuşlarıyla
  oynar: 1. oyuncu Sol Shift / Sol Ctrl, 2. oyuncu Sağ Shift / Sağ Ctrl, 3. ve 4. oyuncu kendi kolunun A / B'si.
- **Branş seç:** **HEPSI** altı yarışmayı sırayla oynatır; istersen tek bir yarışma da seçebilirsin.
  Her yarışma bir kartla açılır (mahalle rekoru ve nasıl oynanacağı), **Shift** başlatır.

1. **KOSU 100 M**: "HAZIRLAN... MARS!" sonrası **Shift** ve **Ctrl**'e (kolda A ve B) sırayla, olabildiğince hızlı
   bas. Tüm şeritler aynı anda koşar, kamera öndekini izler.
2. **ENGELLI KOSU**: aynı koşu, ama şeritlerde çitler var: çiti geçmeden hemen önce **yukarı** ile zıpla.
3. **UZUN ATLAMA**: Shift-Ctrl ile koş, çizgiye gelmeden **yukarı** ile zıpla, sonra **Shift** ile **açı
   ölçerini** durdur. Çizgiye ne kadar yakın atlarsan ve açı ne kadar iyiyse o kadar uzağa gidersin; çizgiyi
   geçersen **FAUL**. Rüzgâr her atlayışta değişir: yardım eder ya da engel olur.
4. **GULLE ATMA**: **A**, **B**, **A**, **B** ile dön, göstergenin tepesine yaklaşınca **yukarı** ile bırak.
5. **HALTER**: ritme basarak **Shift**'e bas, **sol/sağ** ile halteri dengede tut; denge bozulursa **DENGE KAYBETTIN!**.
6. **REFLEKS**: `HAZIR...` yazısından sonra bekle; tabanca ateşlenince hemen **Shift**'e bas. Erken basmak faul
   sayılır. Süre milisaniye olarak yazar.

![Uzun atlama](docs/24_olimpiyat_atlama.png)

- Her yarışmadan sonra sonuç tablosu gelir: birinci 4, ikinci 3, üçüncü 2, dördüncü 1 puan alır; puan 7-segment
  göstergede de görünür. Her yarışmanın **mahalle rekoru** vardır; kırılırsa `YENI REKOR!` yazar. Branş rekorları
  kalıcı RAM alanında (`$02CE–$02DC`) korunur, oyunlar arasında gidip gelindiğinde kaybolmaz.
- Yarış sırasında **Space / Enter** ortak duraklatma menüsünü açar (**DEVAM**, **YENIDEN BASLA** branşı baştan açar,
  **MENUYE DON**); **Esc** ya da **Select + Start** seçme ekranına döner.
- Sonunda **şampiyon** ve **podyum**: madalyalar, konfeti ve `SAMPIYON` yazısı. Toplam puanın rekor tablosuna
  girerse üç harfli adını yazarsın.

![Podyum](docs/25_olimpiyat_podyum.png)

### Koridor 64 (1 oyuncu, birinci şahıs nişancı)

![Koridor 64](docs/14_koridor.png)

90'ların koridor nişancılarının havasında, gerçek zamanlı 3B bir oyun: üssün koridorlarını **gölgeler** basmış.
Onları temizle, **yeşil portala** ulaş. İki bölüm var: **DEPO** ve **REAKTOR**.

| Tuş | İş |
| --- | --- |
| Ok yukarı / aşağı (W / S) | İleri / geri yürü |
| Ok sol / sağ (A / D) | Dön |
| **Ctrl** + sol / sağ | Yana kay |
| **Shift** | Ateş et (basılı tutunca seri) |
| Kapıya doğru yürü | Sarı kapı açılır |
| Space / Enter | Duraklatma menüsü (DEVAM / YENIDEN BASLA / MENUYE DON) |
| Esc (kolda Select + Start) | Menüye dön |

- Kırmızı artılı kutu **+25 can** (+25 puan), sarı fişekler **+12 mermi** (+25 puan); her gölge +100 puan verir.
  Gölgeler yaklaşınca pençe atar; ekran kırmızı yanıp söner. Can sıfırlanırsa bölüm baştan başlar.
- Alttaki çubukta **CAN**, **MERMI**, **LES** (öldürülen / toplam gölge) ve **PUAN** görünür; puan 7-segment
  göstergede de yanar. Başlık ekranında rekor tablosu ve tuş listesi durur; iki bölümü bitirdiğinde puanın ilk üçe
  girerse üç harfli adını yazarsın. Ekran geçişleri kısa solmalarla yapılır.
- **Nasıl çalışıyor:** 6502, her karede 40 ışın gönderir (her 8 piksellik sütun için bir ışın, 8.8 sabit
  noktalı DDA, assembly: `sw/games/koridor/render.s`). Duvarlar karolarla çizilir: her doku sütunu için bir tam
  karo ve duvarın k piksel aşağıdan başladığı 7 karo (oyun açılırken üretilir); görüntünün alt yarısı aynı
  karoların dikey çevrilmişi, zeminin renkleri ayrı paletlerde. Uzaklık ve duvarın yönü gölgelendirmeyi 4
  palet seviyesiyle yapar. Bitmiş görüntü (22 satır x 40 karo) vblank başlar başlamaz tile map'e kopyalanır;
  kopya ışından hızlı olduğu için yırtılma olmaz. Düşmanlar ve eşyalar 16/32/64 piksellik sprite'lardır
  (64'lük, 32'lik çizimin oyun açılırken iki katına büyütülmüşü); her 16 piksellik sütunu, o sütundaki
  duvardan uzaktaysa gizlenir. Hız saniyede yaklaşık 25–30 kare.
- Grafikler ve tablolar `tools/art/koridor_art.py` ile üretilir (`art.txt`, `tables.s`, `tables.h`).

### Doruk'un Yolculuğu (1 oyuncu)

![Doruk'un Yolculuğu başlık](docs/30_doruk_baslik.png)

Pınarköy'ün demirci çırağı Doruk ateşin başında uyuklarken gökyüzü kararır: Küf Kral ve mantar ordusu köyü basıp
Prenses Lale'yi Çürük Kule'ye kaçırır. Doruk babasının çekicini alıp dört dünyayı aşmak için yola çıkar. Amaç her
bölümün sonundaki çanı çalıp ilerlemek, dünya sonlarındaki boss'ları yenmek ve Prenses Lale'yi kurtarmaktır.

![Doruk'un Yolculuğu](docs/31_doruk_oyun.png)

- **Kontroller:** **Sol / sağ** koşar. **Shift (A)** zıplar (kısa basınca alçak, basılı tutunca yüksek; kenardan
  düşerken kısa bir tolerans ve yere değmeden hemen önce basılan zıplamayı hatırlayan tampon var). **Ctrl (B)**
  çekiç sallar: önündeki düşmanlara ve boss'lara vurur, kırılabilir blokları parçalar ve demir sandıkları açar.
  **Space / Enter (Start)** ortak duraklatma menüsünü açar (**DEVAM**, **YENIDEN BASLA**, **MENUYE DON**);
  **Esc** ya da **Select + Start** seçme ekranına döner.
- **Düşmanlar:**
  - **Küfçük:** yürüyen mantar; üstüne basıp ezilebilir (yere değmeden peş peşe ezdikçe zincir puanı katlanır)
    ya da çekiçle vurulur.
  - **Zıplayan mantar** ve **uçan bulut düşmanı:** havadan ya da sıçrayarak gelir, ezilebilir ya da çekiçle vurulur.
  - **Dikenli:** sırtı dikenlidir, üstüne basılmaz; yalnızca çekiçle (ya da kabuk atarak) alt edilir.
  - **Kalkanlı:** üstüne basınca kabuğuna çekilir; kabuğa yürüyüp tekmeleyince hızla kayar, duvarlardan seker ve
    önüne çıkan diğer düşmanları devirir.
- **Sandıklar, kalpler ve kamp ateşi:** Perçinli **demir sandıklar** alttan kafa atarak ya da çekiçle açılır ve
  içinden **ateşböceği** çıkar; 100 ateşböceği bir ekstra can verir. Doruk'un 2 kalbi ve 3 canı vardır; yerdeki
  **kalpler** sağlığı 2'ye tamamlar. Bölüm içindeki **kamp ateşleri** yanından geçince tutuşur ve ara kayıt noktası
  olur (ölünce oradan başlarsın).
- **Dört dünya ve boss'ları** (her dünyada 4 bölüm, toplam 16 bölüm; her dünyanın kendi gökyüzü, arka planı ve müziği var):
  1. **Pınar Ormanı** — *Dev Küfçük* (3 vuruş; yürür ve sıçrar, üstüne basarak ya da çekiçle hasar alır).
  2. **Yankı Mağaraları** — *Sarkıt Yarasası* (3 vuruş; arenada süzülür, çekiçle vurulur).
  3. **Bulut Köprüleri** — *Fırtına Sporu* (3 vuruş; yukarıdan spor yağdırır, çekiçle vurulur).
  4. **Çürük Kule** — *Küf Kral* (5 vuruş; sıçrar ve Küfçük çağırır; yenilince kule kapısı açılır ve final ile
     jenerik başlar).

![Doruk boss savaşı](docs/33_doruk_boss.png)

- **Dünya haritası ve kayıt:** Her dünya bittiğinde bir sonraki dünya açılır; **DUNYA HARITASI** ekranında açılan
  dünyalar arasında **sol/sağ** ile gezilip **Shift / Space** ile girilir. Açılmış dünyalar `$02F8–$02FB` adresinde
  saklanır, kart açık kaldıkça korunur.

![Doruk dünya haritası](docs/32_doruk_harita.png)

- **Rekor tablosu ve demo kipi:** Başlık ekranında **rekor tablosu** durur; oyun bitince puanın ilk üçe girerse
  üç harfli adını girersin. Başlıkta yaklaşık 20 saniye tuşa basmazsan 1-1 bölümünü kendi kendine oynayan **demo
  kipi** başlar; herhangi bir tuş başlığa döndürür.

### Altın Kanca (1–2 oyuncu)

![Altın Kanca başlık](docs/34_altin_baslik.png)

Dedenin eski madeni yıllar sonra yeniden açılır. Yüzeydeki vinçten `-60°` ile `+60°` arasında sallanan kancayı yer
altına salıp **60 saniye** içinde altın, elmas, gizemli çuval ve köstebekleri çekerek bölüm hedefine ulaşmaya
çalışırsın.

- **Üç oyun kipi** (başlık ekranında **yukarı/aşağı** seç, **Shift / Space** başlat):
  - **1 OYUNCU:** tek başına bölüm hedeflerini geçip derinlere in.
  - **2P KARSILIKLI:** iki madenci aynı madende yarışır; turu daha çok para toplayan alır, **3 tur** kazanan
    şampiyon olur. İki oyuncunun halatı yer altında birbirine değerse kıvılcım çıkar ve **ikisi de geri çekilir**.
  - **2P ORTAK:** iki oyuncu aynı kasa ve ortak bölüm hedefi için birlikte çalışır (halat çarpışması burada da geçerlidir).

![Altın Kanca oyun](docs/35_altin_oyun.png)

- **Kontroller:** **Shift (A)** basılı tutunca kanca uzar, bırakınca (ya da kenara/nesneye değince) geri çekilir.
  Ağır bir yükü çekerken **Ctrl (B)** dinamit atıp yükü patlatır ve halatı hemen boşaltır. 2 oyunculuda 1. oyuncu
  **Sol Shift / Sol Ctrl**, 2. oyuncu **Sağ Shift / Sağ Ctrl** (ya da 2. NES kolu A / B) kullanır. **Space / Enter**
  ortak duraklatma menüsünü açar (**DEVAM**, **YENIDEN BASLA**, **MENUYE DON**); **Esc** ya da **Select + Start**
  seçme ekranına döner.
- **Maden katmanları ve nesneler:** Üç tema sırayla gelir: **Toprak Damar**, **Kristal Mağara** ve **Lav Çekirdeği**
  (bazı bölümlerde yer altı akıntısı nesneleri yatayda kaydırır).
  - **Altınlar** (küçük, orta, dev; dev altın çok değerlidir ama ağır çekilir) ve **elmaslar** (küçük, hafif ve çok
    değerli).
  - **Taşlar** (ağır ve ucuz) ve **kemikler**.
  - **Gizemli çuval:** rastgele para, +1 dinamit ya da o bölüm için güç artışı verir.
  - **TNT fıçısı:** kanca değince patlayıp çevresindeki nesneleri yok eder.
  - **Köstebekler:** yer altında yürür, bazıları elinde elmas taşır.
- **Dükkan:** 1 oyunculu ve 2P Ortak kiplerinde bölüm hedefini geçince **DUKKAN** açılır (her bölümde fiyatları
  değişen 5 ürün). **Sol/sağ** ile gez, **Shift (A)** ile al, **Space / Enter** ya da **Ctrl (B)** ile sonraki
  bölüme geç:
  - **DİNAMİT:** B ile ağır yükü patlatır.
  - **GÜÇ İKSİRİ:** ağır nesneleri iki kat hızlı çeker.
  - **ŞANS YONCASI:** gizemli çuvallardan daha iyi ödül çıkar.
  - **ELMAS CİLASI:** elmaslar %50 daha değerli olur.
  - **TAŞ BİLGİSİ:** taşlar 3 kat daha değerli olur.

![Altın Kanca dükkan](docs/36_altin_dukkan.png)

- **Rekor tablosu:** Başlık ekranında **REKOR TABLOSU** görünür; kasa 7-segment göstergede de yanar. Hedefe
  ulaşılamayınca **OYUN BITTI** gelir ve puanın ilk üçe girerse üç harfli adını yazarsın.

---

## 7. Kontroller

| | 1. oyuncu | 2. oyuncu | 1–4. oyuncu |
| --- | --- | --- | --- |
| Yönler | W A S D, kart butonları (BTNU/BTND/BTNL/BTNR) | Ok tuşları | NES/SNES kolu |
| A | Sol Shift, BTNC (orta buton) | Sağ Shift | A |
| B | Sol Ctrl | Sağ Ctrl | B |
| Select / Start | Tab / Space | Backspace / Enter | Select / Start |
| Menüye dön | Esc | Esc | Select + Start |

Kart butonları ve klavye, 1. oyuncunun kolunun yerine geçer, ikisi aynı anda da çalışır. Klavyede **Shift her
zaman A, Ctrl her zaman B**'dir (solda 1., sağda 2. oyuncu). Tek oyunculu oyunlar iki klavye oyuncusunu da dinler:
ok tuşları ve Sağ Shift ile de oynanır.

**Ok tuşları ve kartın USB denetleyicisi:** Nexys 4 DDR'ın PIC24 yazılımı sol, yukarı ve aşağı ok tuşlarını
başlarındaki `E0` olmadan gönderir (yalnızca sağ ok `E0 74` gelir); bu, Digilent forumlarında bilinen bir
hatadır. Konsol iki biçimi de ok tuşu sayar (bu yüzden sayısal tuş takımındaki 8 4 2 6 de 2. oyuncuyu yürütür).
Ayrıca tek başına gelen bir `E0`/`F0` 10 ms sonra unutulur (yoksa bir sonraki tuş yanlış yere yazılıp "takılı"
kalıyordu) ve klavye takılınca gönderdiği `AA` tüm tuşları bırakılmış sayar.

**NES/SNES kolu bağlantısı (Pmod JA, üst sıra 1–4, alt sıra 7–10):**

| Pmod JA pini | Sinyal |
| --- | --- |
| JA1 | LATCH (tüm kollara ortak) |
| JA2 | CLOCK (tüm kollara ortak) |
| JA3 | 1. kol DATA |
| JA4 | 2. kol DATA |
| JA7 | 3. kol DATA |
| JA8 | 4. kol DATA |
| VCC / GND | Kolların 3,3 V beslemesi ve toprağı |

Kolları **3,3 V'tan besle, 5 V kullanma**: 5 V'luk DATA hattı FPGA pinine zarar verebilir. İlk kolu takmadan
önce DATA hattını multimetreyle ölçmek iyi olur.

**Klavye hakkında:** Ucuz klavyeler aynı anda basılan bazı tuş kombinasyonlarını iletmez (ghosting). Kartın USB
denetleyicisi de en fazla 6 normal tuş + Shift/Ctrl gibi tuşları geçirir. İki kişi tek klavyede oynarken bazı
tuşlar takılırsa bu donanım sınırıdır.

---

## 8. Oyunları flash'a yazmak (güç verince kendiliğinden açılsın)

Bu adım isteğe bağlı. Yapılınca kart, bilgisayara bağlı olmadan da açılışta menüye gelir.

1. **Program Device**'ı aç, bitstream yolu aynı kalsın.
2. **Program configuration memory (SPI flash)** kutusunu işaretle. Altında iki alan açılır:
   - **Data file**: `amiral64/sw/build/cart.bin`
   - **Flash offset**: `0x400000` (varsayılan değer)
3. **Program** de. Önce bitstream flash'a yazılır ve doğrulanır, sonra kartuş verisi; toplam 30–60 saniye.
   Messages'ta `Configuration memory programmed and verified` ve `cart.bin written to flash at 0x400000 and
   verified` yazar.
4. Kartı kapat. **JP1 (MODE) jumper'ını QSPI** konumuna al. Kartı aç.
5. Birkaç saniye içinde logo, sonra menü gelir. Menünün sağ alt köşesinde artık **FLASH** yazar.

Tcl Console'dan aynısı: `program_hw_cfgmem`, ardından `vivadomac_write_flash -offset 0x400000 sw/build/cart.bin`.

Kartuş görüntüsü 384 KB'tır. Oyunlar bunu aşarsa `tools/mkcart.py` `the cartridge is full` diye durur, fazlası flash'a taşmaz. Flash'ta bitstream'den sonra 12 MB boş yer var (yükleme hızı 6,25 MHz SPI ile yaklaşık 780 KB/s). Flash'ta geçerli bir kartuş varsa boot ROM onu kullanır, yoksa bitstream'in içindekini (**BRAM**). Flash'taki
oyunları değiştirmek için yalnızca 1–3. adımlar yeterlidir.

---

## 9. Kartta yapılacak testlerin listesi

Sırayla dene ve her biri için ✓ ya da gördüğün farkı not al:

- [ ] Programlamadan sonra parıltılı açılış animasyonu ve arpej geliyor (5.1)
- [ ] Seçme ekranında dokuz oyun kartı var, sağ üstte `BRAM`; sol/sağ ile şerit kayıyor, başlık değişiyor (5.2)
- [ ] Müzik kutusunda konsol parçalarının yanı sıra oyun şarkıları (`OYUN: SARKI`) çalıyor ve kanal çubukları oynuyor
- [ ] Bir oyundan Select + Start (ya da Esc) ile dönünce animasyonsuz, aynı oyun seçili geliyor
- [ ] Select basılıyken CPU RESET: boot ROM menüsü; Serial Terminal'de `AMIRAL 64 BOOT ROM` ve `K65>` (5.3)
- [ ] Monitörde `W 8406 FF` yazınca alttaki 8 LED yanıyor
- [ ] Klavye: A/D ile seçme ekranında gezinme; oyunda W+A+Sol Shift ile Yukarı+Sol+Sağ Shift aynı anda
- [ ] NES kolu: menüde gezinme, Fitil Arenası'nda her kolun kendi oyuncusu
- [ ] Kristal Ocak: kazma, düşen kaya, kristal toplama, üst satırın kaymadan durması; dinamit, grizu, araba,
      karanlıkta fener; müzik (APU v2'de dalga kanalı) ve efektler; ocak seç ekranında yıldızlar ve rekor girişi
- [ ] Yıldız Muhafızı: ateş sesi, patlama, düşman ateşi, güçlendirmeler, boss savaşı
- [ ] Fitil Arenası: 2–4 oyuncu ve 3/5 tur seçimiyle bir maç; 2. oyuncu dört ok tuşuyla da yürüyor, kimse sol duvardan çıkamıyor
- [ ] Mahalle Olimpiyatı: altı yarışma, duraklatma menüsü, branş rekorları ve şampiyon podyumu
- [ ] Blok Yağmuru: döndürme, tutma, sıra silme, dörtlüde ekran sarsıntısı ve kutlama, seviye artınca hızlanma, başlıkta demo
- [ ] Tılsım: el oynama ve atma, puanlamanın adım adım gösterilmesi, kapı açılınca pazar, tılsım alıp satma
- [ ] Koridor 64: koridorlarda yürüme/dönme/yana kayma, gölge vurma, sarı kapı, duraklatma menüsü ve puan
- [ ] Doruk'un Yolculuğu: koşma, zıplama, çekiç, sandık, kamp ateşi, dünya haritası ve boss savaşı
- [ ] Altın Kanca: 1P ve 2P kiplerinde kanca atma/çekme, halat çarpışması, dinamit ve dükkan
- [ ] Flash'a yazıp JP1 QSPI'deyken güç verince menünün `FLASH` ile gelmesi (8. bölüm)

---

## 10. Sorun giderme

| Belirti | Olası neden ve çözüm |
| --- | --- |
| Open Target'ta cihaz yok | Kablo **PROG/UART** portunda mı, kart açık mı? Başka bir program (ör. açık bir seri terminal) USB'yi tutuyor olabilir; kabloyu çıkarıp tak |
| Program Device hata veriyor | Messages'taki satırı not al. Güç anahtarını kapatıp aç, tekrar dene |
| Ekran siyah, monitör "sinyal yok" diyor | VGA kablosu ve monitör girişi. Serial Terminal'de `AMIRAL 64 BOOT ROM` geliyorsa tasarım çalışıyor, sorun görüntü tarafında |
| Ekran siyah, UART'ta da bir şey yok | CPU RESET'e bas. Hâlâ yoksa bitstream'in doğru yüklendiğinden emin ol (Messages). Bu, kartta ilk kez denenen bitstream olduğu için bildirilmesi gereken önemli bir bulgudur |
| Görüntü kaymış, titriyor | Monitörün otomatik ayarını kullan; çözünürlük 640x480 @ 60 Hz |
| Seçme ekranı yerine boot ROM menüsü geliyor | Açılışta Select (Tab) basılı mı, ya da bir NES kolunda Select takılı mı kalmış? Kartuş eski (launcher'sız) olabilir: `make -C sw` ve yeniden bitstream |
| Sentez `bram: cannot open cart_40.mem` (ya da `cart_20.mem`) hatasıyla duruyor | Proje, kartuş 384 KB'a (96 blok) büyümeden önce oluşturulmuş: içinde yalnızca `cart_00…3f.mem` (ya da daha azı) var. `vivado/create_project.tcl`'i yeniden çalıştır (2. bölüm) ya da Tcl Console'da eksik `add_files ../sw/build/cart_NN.mem` satırlarını (`cart_5f.mem`'e kadar) ekle |
| Menüde `KARTUS BULUNAMADI` | `make -C sw` çalıştırılmadan bitstream üretilmiş olabilir. `make -C sw`, sonra yeniden Generate Bitstream |
| Ses yok | Kulaklığı kartın ses jakına tak, sesi biraz aç. Açılış melodisi her resetten sonra çalar |
| Klavye çalışmıyor, BUSY (sarı) LED yanıp sönüyor | PS/2 hatlarında FPGA'nın pull-up'ları yoksa PIC24 tuşları gönderemez. 20 Kasım'dan önceki bitstream'lerde bu eksikti: VivadoMac'i ve bitstream'i yeniden üret. Klavyeyi **USB HOST** portuna doğrudan tak (hub olmaz) |
| 2. oyuncunun ok tuşları çalışmıyor (yalnızca sağ ok çalışıyor) | 26 Kasım'dan önceki bitstream: kartın USB denetleyicisi sol/yukarı/aşağı okları `E0`'sız gönderiyor (7. bölüm). `make -C sw` ve yeniden Generate Bitstream |
| Bir karakter kendi kendine bir yöne gidiyor, tuş takılı kalmış gibi | Aynı eski bitstream'deki "yalnız E0" hatası. Yeni bitstream'le düzelir; o an için klavyeyi çıkarıp takmak tüm tuşları bırakır |
| Klavye hâlâ çalışmıyor | Serial Terminal'de W'ye basılı tutarken `D 8210` yaz: dördüncü bayt `20` olmalı. Hep `00` ise tuş FPGA'ya ulaşmıyor; başka (sade, multimedya tuşsuz) bir USB klavye dene |
| Flash'tan açılmıyor | JP1 QSPI'de mi? 8. bölümdeki iki yazma işlemi de `verified` ile bitti mi? |

---

## 11. Karta yüklemeden denemek

**Sanal kart (asıl tasarım):** VivadoMac'te Flow Navigator > **Virtual Board**. Sentezlenen tasarımın kendisi
Verilator ile Mac'te çalışır: VGA ekranı, LED'ler, 7-segment, switch'ler, butonlar ve UART ekranda; ekrana
tıklayınca Mac klavyesi kartın USB klavyesi olur (sağ ⌘ = Sağ Ctrl, 2. oyuncunun B'si). Pencerede hangi Mac tuşunun hangi konsol
düğmesi olduğunu gösteren bir tablo var; basılı tuşlar orada yanar. Gerçek hızın yaklaşık onda biriyle çalışır,
yani oyunlar ağır çekimde akar ama donanımın doğru çalışıp çalışmadığı birebir görülür. İlk açılışta sentez ve
derleme bir iki dakika sürer. `tests/run_tests.sh vboard` aynı şeyi pencere açmadan dener.

**Emülatör (yalnızca yazılım, gerçek hızda):**

Kart yokken oyunları Mac'te Python emülatörüyle çalıştırıp ekran görüntüsü alabilirsin. `boot.bin` ve `cart.bin`
depoda yok (yalnızca `.mem` dosyaları var), önce `make -C sw` çalıştır:

```sh
python3 tools/emu6502.py run sw/build/boot.bin --cart sw/build/cart.bin --frames 150 --png menu.png
```

Açılışta launcher gelir (yaklaşık 50. karede seçme ekranı). `--pad1 "160:04,170:00,180:80"` gibi bir parametreyle belirli karelerde kol tuşu basılabilir (onaltılık:
`80` A, `40` B, `20` Select, `10` Start, `08` yukarı, `04` aşağı, `02` sol, `01` sağ).

## 12. Testler

```sh
tests/run_tests.sh          # hepsi (yaklaşık 20 dakika)
tests/run_tests.sh sw       # yazılım: emülatörde boot ROM, launcher ve dokuz oyunun senaryolu testleri (Kristal Ocak'ın dokuz bölümü baştan sona oynanır), ekran görüntüleri sw/build/shots
tests/run_tests.sh sim      # VHDL testbench'leri (GHDL)
tests/run_tests.sh flow     # VivadoMac ile sentez, yerleştirme, bitstream
tests/run_tests.sh vboard   # sentezlenen tasarım VivadoMac'in sanal kartında: klavyeyle launcher, Kristal Ocak'ta 1-1 oynanır
```

Windows'ta betik MSYS2 üzerinde çalışır: zsh ve cc65 kurulu olmalı, GHDL yolu `GHDL=/c/msys64/ucrt64/bin/ghdl tests/run_tests.sh sim` gibi verilir.

Yazılım testlerinin yalnızca bir kısmını çalıştırmak için `make -C sw test T=...` kullan. Bölüm adları
`sw/tests/test_sw.py` içindeki `#@` satırlarında, virgülle birden fazla verilebilir. Hızlı bir kontrol için
`make -C sw hizli` her şeyi derler, boyut tablosunu ve kartuşun doluluğunu yazar (emülatör çalışmaz).

```sh
make -C sw test T=kristal,launcher   # yalnızca bu iki bölüm
make -C sw test T=doruk_tum          # Doruk'un bütün bölümleri bot ile baştan sona
make -C sw hizli
```

`doruk_tum` her bölüm için yaklaşık bir dakika sürer, bu yüzden `T` verilmeyince çalışmaz; yalnızca adıyla seçilir.

Bu belgedeki ekran görüntüleri emülatörden alınır. Bir oyun değişince yeniden üret:

```sh
make -C sw test && python3 tools/docshots.py
```

Görüntülerin çoğu, testlerin oyunları oynarken aldığı ekranlardır (`sw/build/shots`). `docshots.py` bunları
`docs/` klasörüne kopyalar. Önyükleme menüsü, Kristal Ocak ve Fitil Arenası sahnelerini ise kendisi oynar.

## 13. Klasörler

| Klasör | İçerik |
| --- | --- |
| `hw/` | Sentezlenen VHDL. Üst seviye: `konsol_top` (pinler, MMCM, STARTUPE2), içinde `konsol_core` |
| `hw/t65/` | T65 6502 çekirdeği (BSD benzeri lisans, `NOTICE.md`) |
| `hw/sim/` | Testbench'ler ve simülasyon modelleri (Xilinx primitive'leri, SPI flash) |
| `constr/` | Nexys 4 DDR pinleri |
| `sw/` | 6502 yazılımı: `boot/` boot ROM, `lib/` C oyun kütüphanesi (`bigtext.c`: büyük gölgeli başlık harfleri), `games/` launcher ve dokuz oyun, `tests/` |
| `tools/` | `emu6502.py`, `ppu_model.py`, `apu_model.py`, `gfx.py` (metin çizimden karo/sprite), `font.py`, `mkcart.py`, `bin2mem.py` (ikilik dosyadan `.mem` başlatma dosyası), `lz.py` (kartuşun LZ sıkıştırıcısı), `cartfill.py` (kartuş görüntüsü ne kadar dolu), `jukebox.py` (oyunların müziklerini launcher'ın müzik kutusu için tek veri bloğuna toplar); `sesc.py` (MML derleyici), `sesdinle.py` (müzikten WAV); `kristal_sim.py` (Kristal Ocak kural modeli ve rota çözücü), `kristal_levels.py` (bölüm paketleyici); `doruk_gen.py` (Doruk'un bölüm metinlerini üretir), `doruk_levels.py` (bölüm metinlerini kartuşun okuduğu `.dat` verisine paketler), `doruk_bot.py` (emülatörde Doruk'u oynayan bot), `doruk_scan.py` (bölümleri bot ile oynatıp sonucu yazar), `doruk_demo.py` (başlık ekranındaki demonun kaydı), `doruk_shot.py` ve `doruk_tour.py` (Doruk'tan ekran görüntüsü alır); `docshots.py` (bu belgedeki ekran görüntüleri), `sizes.py` (oyunların bellek tablosu); `art/` launcher, Blok Yağmuru, Tılsım, Yıldız Muhafızı, Fitil Arenası, Kristal Ocak, Mahalle Olimpiyatı, Koridor 64, Doruk'un Yolculuğu ve Altın Kanca grafiklerini (Koridor 64'ün açı ve uzaklık tablolarını da) üreten betikler (`art.txt` dosyaları bunlardan üretilir), `art/amiral_emblem.py` launcher'ın dümen ve çapa amblemi, feneri ve dalgaları (`amiral_art.py` kullanır), `art/pix.py` piksel çizim yardımcıları, `art/preview.py` bir `art.txt`'yi PNG'ye döker |
| `vivado/` | `create_project.tcl`, `build_bitstream.tcl`, `sources.tcl`; `virtual_board_test.tcl` tasarımı VivadoMac'in sanal kartında pencere açmadan çalıştırır (`tests/run_tests.sh vboard`) |
| `build/plan/` | Faz ilerleme notları (`faz4.md`, `faz5.md`, `faz8-jukebox.md`) |
| `docs/` | Bu belgedeki ekran görüntüleri (emülatörden) |

## 14. Donanım özeti

- Tek saat: 100 MHz osilatörden MMCM ile 25 MHz. İşlemci saat yetkilendirmesiyle 6,25 MHz'te (ya da 1,79 MHz)
  çalışır.
- Bellek haritası: `$0000-$7FFF` RAM, `$8000-$8FFF` G/Ç, `$9000-$DFFF` oyun RAM'i, `$E000-$FFFF` boot ROM.
  Kartuştaki bütün oyunlar `$0400`'e yüklenir (en çok 31 KB; Tılsım 25 KB), değişkenleri
  `$9000`'da durur (`sw/game_c_low.cfg`). Kartuş dizinindeki her kayıt kendi yükleme adresini taşır; `$9000`'a
  yüklenen bir oyun en çok 20 KB olabilir, şu an kartuşta öyle bir oyun yok.
  `$0210-$02FC`: oyunlar arası küçük kayıt alanı (en iyi puanlar, launcher'ın son seçimi).
- Kartuş: 384 KB (96 x 4 KB blok RAM; flash'ta 12 MB'a kadar yer var, bölüm 8), dizinde en çok 16 kayıt (launcher + en çok 15 oyun, LZ sıkıştırmalı); ilk kayıt bayrağıyla launcher olabilir. Boot ROM
  `$FFF0`'da bir giriş sunar: `A` = dizin sırası ile `JSR $FFF0` o oyunu yükleyip başlatır.
  Register listesi: `sw/include/konsol.inc` ve `hw/` içindeki her bloğun baş açıklaması.
- PPU: 320x240, VGA 640x480 @ 60 Hz'te 2 kat büyütülmüş; 64x32 karo haritası ve kaydırma; 256 karo; 16x16'lık 64
  sprite (satır başına 16); 16 palet x 16 renk (4096 renkten); vblank NMI, raster IRQ, OAM DMA, çarpışma bayrakları.
- APU v2: 2 kare dalga, üçgen, gürültü ve 32 örneklik bir dalga kanalı; sönümlenen zarf, atak/sürdürme, kare
  dalgalarda sweep, seçilebilir çıkış alçak geçireni. Çıkış açık-drenaj `AUD_PWM` üzerinden birinci dereceden
  delta-sigma ile verilir. v1'in bütün registerları yerinde durur: yalnızca v1'i bilen bir program aynı sesi
  verir (registerlar aşağıda).
- Ses motoru (`sw/lib/ses.s`): Müzik ve efektleri NMI'da, karede bir kez çalar. Oyunların müzikleri
  `games/<oyun>/muzik.ses` dosyalarında MML ile yazılır, `tools/sesc.py` ile derlenir. Ortak çalgılar
  `sw/lib/ortak.ses` dosyasındadır. Bir efekt müziğin bir kanalını ödünç alır, bitince geri verir. v1 bir
  APU'da dalga kanalı susar, gerisi çalar. Kartsız dinlemek için `make -C sw ses-dinle` her şarkıyı ve efekti
  `sw/build/ses/*.wav` olarak yazar.

**APU registerları** (`$8100` + 4 x kanal; kanal 0–1 kare, 2 üçgen, 3 gürültü, 4 dalga `$8114`):

| Adres | İş |
| --- | --- |
| +0, +1 | Periyot (12 bit). Kare f = 1,5625 MHz / (8 (P+1)); üçgen ve dalga f = 1,5625 MHz / (32 (P+1)); gürültü: her P+1 tıkta bir LFSR adımı |
| +2 | bit 3–0 ses, bit 5–4 kare görev oranı (12,5 / 25 / 50 / 75 %), bit 6 gürültü kısa mod, bit 7 sönüm açık |
| +3 | bit 3–0 sönüm hızı, bit 7–4 uzunluk (n x 4 kare, 0 = sonsuz). Yazmak notayı başlatır |
| `$8110` | Ana ses (bit 3–0; 0 amfiyi de kapatır) |
| `$8111` | Kanal açma maskesi (bit 4–0) |
| `$8112` | Okuma: sürüm `$A2` (v1 kanal etkinliğini verir) |
| `$8113` | Çıkış alçak geçireni (bit 1–0): 0 kapalı, 1–3 = 15,5 / 7,8 / 3,9 kHz |
| `$8118`, `$8119` | Kare 0, 1 sweep: bit 7 açık, bit 6–4 her n+1 karede, bit 3 periyot aşağı (perde yukarı), bit 2–0 kaydırma |
| `$811A`–`$811E` | Kanal 0–4 atak/sürdürme: bit 7–4 atak (0 = hemen), bit 3–0 sönümün duracağı ses |
| `$8120`–`$812F` | Dalga RAM'i: 4 bitlik 32 örnek, önce yüksek yarım bayt |
- Kaynak kullanımı (VivadoMac sentez raporu): 3.787 LUT ve 135 blok RAM'in 87'si, Fmax 48,8 MHz (hedef 25 MHz). Kartuşun boş (hep `$FF`) bankları sentezde kırpıldığı için 96 bankın hepsi blok RAM tutmuyor; 96 bank da dolarsa yaklaşık 110 blok RAM gerekir. 128 bank (512 KB) sığmaz. Kartuşta dokuz oyun 261 KB tutuyor, 123 KB boş.
