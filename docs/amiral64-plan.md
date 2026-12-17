# AMIRAL 64: Büyük Güncelleme Faz Planı

Hazırlayan: ŞEF. Keşif: MEHMET (`build/plan/mehmet_rapor.md`, depoda yok), MURAT (`build/plan/murat_rapor.md`, depoda yok). Tarih: 2026-11-30.

## Neden bu plan

Kullanıcılardan gelen yorumlar:

| Kaynak | Yorum | Koddaki gerçek neden |
|---|---|---|
| Açılış | "Çok jenerik", reklamlardan büyük beklentiyle geliyorlar | Ekranda "RETRO KONSOL" ve "6502 . NEXYS 4 DDR" yazıyor, AMIRAL 64 adı hiçbir yerde geçmiyor. Açılış 4 saniyelik bir halka kıvılcım animasyonundan ibaret |
| Fitil Arenası | Çok beğenildi, akıcı | Örnek alınacak oyun: bigtext başlıklar, palet döngüsü, çok kareli animasyonlar, tur akışı ve jingle'lar |
| Blok Yağmuru | Fena değil, eski ses kötüydü | Ses motoru zaten yenilendi. Yalnızca ortak cilalar yapılacak |
| Tılsım | "Balatro tarzı akışla alakası yok, joker sistemi bile yok" | 24 tılsım (joker) kodda var ama ilk kapıda şerit boş ve tılsımlar küçük ikonlar. Kör seçimi, kazanç dökümü ve paket açma ekranları yok, ekranlar geçişsiz değişiyor. Oyunda yalnızca 889 bayt yer kaldı |
| Yıldız Muhafızı | "Çok basit, yalnızca hızlanıyor" | Dalga yalnızca bir sayaç. Güçlendirme, boss, formasyon ve paralaks yok. Üç düşman türü, iki karelik patlama var |
| Mahalle Olimpiyatı | "Yavan, tatsız, görseli çok kötü" | Altı karo, tek koşucu sprite'ı, düz yeşil ekran. Branşlar sırayla oynanıyor, yan yana yarış yok. Üç tek tuşlu branş var, tören yok |
| İstek | 2D platform: zıplama, mantarları ezme, hikâye, prensesi kurtarma | Yeni oyun: **DORUK'UN YOLCULUĞU** |
| İstek | Sallanan kancayla yer altından altın toplama, 1–2 kişilik | Yeni oyun: **ALTIN KANCA** |

## Değişmez kurallar

1. **Sentez yok.** Vivado sentezi, `flow` ve `vboard` çalıştırılmaz. Donanım (VHDL) değişmez. Bütün işler 6502 yazılımı, araçlar ve emülatörle yapılır. Tek istisna hafif GHDL testleri (`run_tests.sh sim`): bunlar en sonda bir kez çalışır.
2. **Hızlı ve hafif kontrol.** Her iş, yalnızca kendi oyununun testleriyle doğrulanır (Faz 1'de `make -C sw test T=<oyun>` eklenir). Ayrıca boyut tablosu (`tools/sizes.py`), kare bütçesi testi (ana döngü her karede dönmeli) ve ŞEF'in göz kontrolü için ekran görüntüleri kullanılır. Tam test yalnızca dalga sonlarında çalışır.
3. **Özgünlük.** Yeni oyunlar türlerinin mekaniklerini kullanır, ama hiçbir mevcut oyunun adını, karakterini, çizimini, müziğini ya da bölümünü kopyalamaz. Karakterler, hikâye ve sanat bize ait.
4. **Her faz kendi başına derlenir, testleri geçer ve kendi commit'i olur.** Kartuş her an açılabilir durumda kalır.
5. **Kartuş 384 KB (96 blok) kalır** (donanım değişmeyeceği için). Yer kartuş sıkıştırmasıyla açılır (Faz 1).
6. Onaydan sonra soru sorulmaz. Kararsız kalınan yerde bu plandaki varsayılan uygulanır, sapmalar faz notuna yazılır.

## Ekip ve çalışma düzeni

| Kim | Görev |
|---|---|
| **ŞEF** | Planı yönetir, işleri dağıtır, her işi inceler (diff, boyut, test, ekran görüntüsü). Ortak dosyaları (Makefile kartuş listesi, `test_sw.py` birleşmeleri, README) birleştirir, commit'leri atar, dalga sonu tam testi koşturur |
| **MURAT** | Altyapı ve kaydırmalı oyun: Faz 1 (kartuş/kütüphane), Faz 2 (AMIRAL 64 açılışı ve launcher), Faz 6 (Doruk'un Yolculuğu) |
| **MEHMET** | Oyunların yenilenmesi ve Altın Kanca: Faz 3 (Yıldız), Faz 4 (Olimpiyat), Faz 5 (Tılsım), Faz 7 (Altın Kanca) |

- Her çalışan kendi **git worktree**'sinde ve kendi dalında çalışır, böylece birbirlerinin derlemesini bozmazlar. ŞEF incelediği işi `main`'e alır.
- Her çalışan ilerlemesini `build/plan/<faz>.md` dosyasına yazar: ne bitti, ne kaldı, ölçümler. Bağlam dolarsa iş bu dosyadan devam eder.
- Bir faz bitince çalışan ŞEF'e tek satırlık haber verir. ŞEF'in kontrol listesi:
  - derleme temiz mi,
  - oyun boyut sınırının içinde mi,
  - `T=<oyun>` testleri geçiyor mu,
  - ana döngü her karede dönüyor mu,
  - ekran görüntüleri gözle bakılınca iyi mi.

  Geri bildirim aynı gün döner.

### Zaman çizelgesi (dalgalar)

| Dalga | MURAT | MEHMET | ŞEF |
|---|---|---|---|
| 1 | Faz 1: Altyapı | Faz 3: Yıldız Muhafızı v2 | İnceleme, birleştirme |
| 2 | Faz 2: Açılış ve launcher | Faz 4: Mahalle Olimpiyatı v2 | İnceleme, dalga 1–2 tam test |
| 3 | Faz 6: Doruk'un Yolculuğu | Faz 5: Tılsım v2, ardından Faz 7: Altın Kanca | İnceleme |
| 4 | Faz 8: ortak cilalar (paylaşılır) | Faz 8: ortak cilalar (paylaşılır) | Faz 9: belgeler, son test |

## Kartuş bütçesi

Şu an 256 KB'ın 178,8 KB'ı dolu, 83 KB boş (bu rakamlar o günkü ölçümdür, kartuşun sonradan 384 KB (96 blok) olduğu görüldü). Tahmini eklenecekler:

| Kalem | Tahmin |
|---|---|
| Doruk'un Yolculuğu (kod + EK + bölüm verisi) | ~40 KB |
| Altın Kanca | ~24 KB |
| Yıldız v2 (`$0400`'a geçer) | +12 KB |
| Olimpiyat v2 (`$0400`'a geçer) | +12 KB |
| Tılsım v2 (EK büyür) | +6 KB |
| Launcher v2 (`$0400`'a geçer) | +6 KB |
| **Toplam** | **~100 KB** |

Bu yük 83 KB'ı aşıyor. Çözüm Faz 1'deki **kartuş sıkıştırması**: kayıtlar kartuşta sıkıştırılmış durur, boot ROM yüklerken açar. Tahmini kazanç %35–50 (60–80 KB), donanım değişmez. Her fazın sonunda kartuş doluluğu ölçülür. Çizelge `docs/boyutlar.md`'ye eklenir.

---

## Faz 1: Altyapı (MURAT)

**Yapılacaklar**
- **Kartuş dizini 8'den 16 kayda çıkar.**
  - Değişecek yerler:
    - `mkcart.py`: 8 sınırı.
    - `boot.s`: `dir` alanı, `read_dir`, `check_dir`.
    - **`entry_ptr` 8-bit taşma hatası:** dizin 8 ve sonrasını bozuyor, düzeltilir.
    - Boot ROM yazı menüsünde satır çakışması: liste iki sütun olur ya da satır aralığı daraltılır.
  - Oyunlar `$200` yerine `$400`'den başlar (16 x 32 + 16 bayt).
  - Test: 10 kayıtlı bir deneme kartuşuyla 9. ve 10. kayıt boot ROM'dan ve `$FFF0` API'sinden yüklenir.
- **Kartuş sıkıştırması.**
  - `mkcart.py`, kaydı basit bir LZ biçiminde (LZ4 benzeri, açıcısı küçük) sıkıştırır. Dizin bayrağı bit1 bunu "sıkıştırılmış" diye işaretler.
  - Boot ROM'a 6502 açıcı eklenir (~250 bayt, boot ROM'da 5,8 KB boş var).
  - EK veri de sıkıştırılabilir: `k_ek_yukle` aynı açıcıyı `$FFF3` gibi yeni bir API girişinden çağırır.
  - Test: her oyunun açılmış hali orijinaliyle bayt bayt aynı. Ayrıca yükleme süresi ölçülür, hedef 1 saniyenin altı.
- **Hızlı test.**
  - `make -C sw test T=yildiz,launcher` yalnızca istenen bölümleri çalıştırır (`test_sw.py`'ye bölüm filtresi).
  - `make -C sw hizli`: derleme, boyut tablosu ve kartuş doluluğu kontrolü.
- **Ortak kütüphane eklemeleri** (`sw/lib`, oyun yalnızca kullandığını bağlar):
  - `k_fade(hedef, kare)`: paletleri karartma ya da açma geçişi. Ayrıca beyaz flaş ve ekran sarsıntısı yardımcısı.
  - `kamera.c`: yatay sütun akıtma (görünmeyen sütuna yeni sütun yazar), kamera takibi, sabit HUD için `k_split` kalıbı.
  - `knmi.s`: ikinci raster bandı (paralaks için iki kesme hattı). Testi emülatörde yapılır.
  - `msprite.c`: metasprite (çok parçalı nesne tablosu, çevirme), animasyon tablosu, çalışırken desen yuvasına kopyalama (vblank'ta).
  - `kutu.c`: hikâye metin kutusu. Çerçeve çizer, harf harf yazar (tık sesiyle), A ile hızlanır veya geçilir.
  - `rekor.c`: ortak rekor tablosu (oyun başına ilk 3 puan ve 3 harfli isim) ve **isim girme ekranı** (80'ler atari tarzı).
    - Önce RAM'de kalıcı bir alan seçilir: `$0200–$02FF` taranır, boot ROM'un ve oyunların dokunmadığı yer belirlenir, gerekirse bir sayfa ayrılır.
    - Launcher rekorları kartlarda gösterir.
  - `durak.c`: ortak duraklatma menüsü (DEVAM / YENİDEN / MENÜ), aynı görünüm ve sesle.

**Bitti sayılması için**
- 16 kayıtlı ve sıkıştırılmış kartuşla bütün eski testler geçer.
- Kartuşta en az 60 KB daha boş yer açılmıştır.
- Yeni kütüphane parçalarının her biri için küçük bir emülatör testi vardır.

---

## Faz 2: AMIRAL 64 açılışı ve ana menü (MURAT)

**Marka:** Konsolun adı **AMIRAL 64**. "RETRO KONSOL" ve "NEXYS 4 DDR" yazıları ekrandan kalkar; UART satırında `AMIRAL 64 BOOT ROM` yazar. Firma adı: **AMIRAL OYUN EVİ**. Özgün logo: dümen ve çapadan oluşan bir amblem, yanında metalik, gölgeli AMIRAL 64 harfleri.

**Yapılacaklar**
- **Boot ROM açılışı** (soğuk açılışta, yarım saniye):
  - Kısa bir "sistem sınaması" satırı: `AMIRAL 64  64K RAM  5 KANAL SES  HAZIR` (80'ler havası).
  - Boot ROM menüsünün logosu da yeni markaya geçer.
- **Launcher açılış sahnesi** (yaklaşık 6–7 saniye, A/Start ile atlanır):
  1. Gece denizi: yıldızlar, iki bantlı paralaks dalgalar (ikinci raster bandı), ufukta deniz feneri.
  2. Fener ışığı ekranı süpürür. Işığın geçtiği yerde amblem ve harfler belirir (palet döngüsü).
  3. Harfler tek tek metalik bir parıltıyla yanar, ardından beyaz flaş gelir.
  4. Slogan daktiloyla yazılır: "ÜÇ KANAL YETMEZDİ. BEŞ KANAL!" ya da benzeri.
  5. Açılış fanfarı beş kanalın hepsini gösterir: dalga kanalında melodi, kare kanallarında brass akorları, üçgende bas, gürültüde trampet.
- **Ana menü v2:**
  - En çok 16 oyun. Şerit kart genişliği 7 karo olur, gerekirse sayfalanır. İki yeni simge gelir. Palet planı yeniden yapılır: simgeler palet paylaşır, sprite paleti ayrılır.
  - Kartta oyuncu sayısı, tür, **en iyi puan ve isim** (rekor alanından) ve yeni oyunlarda "YENİ" rozeti görünür.
  - Arka planda canlı bir sahne (dalgalar, yıldızlar), menü müziği. Oyun değişince kısa bir "seçim" sesi ve başlığın kayarak gelmesi.
  - **Üst menü sekmeleri:** OYUNLAR / MÜZİK KUTUSU (her oyunun şarkıları ve efektleri, kanal göstergeleriyle) / KOL TESTİ (dört kol ve klavye tuşlarını canlı gösterir) / HAKKINDA (konsol özellikleri, ekip ve teşekkürler, kayan yazı).
  - **Gösteri kipi:** menüde 30 saniye tuşa basılmazsa açılış sahnesi ve oyun tanıtım ekranları sırayla döner.
- Launcher, `$9000`'daki 20 KB'a sığmadığı için `$0400`'a taşınır (LOW).
- `test_sw.py`'deki "RETRO KONSOL" kontrolleri ve launcher testleri güncellenir. Yeni sekmeler ve gösteri kipi için de test yazılır.

**Bitti sayılması için**
- Açılıştan menüye kadar her şey emülatörde testten geçer.
- Ekran görüntüleri ŞEF'in göz kontrolünden geçer: açılışın 4 karesi, menü, müzik kutusu, kol testi.
- Oyundan dönünce açılış atlanır ve aynı oyun seçili gelir (eski davranış korunur).

---

## Faz 3: Yıldız Muhafızı v2 (MEHMET)

Hedef: "yalnızca hızlanıyor" yorumunu bitirmek. Oyun dört sektörden oluşur, her sektörün kendi düşmanları ve sonunda bir boss'u vardır.

**Yapılacaklar**
- **Yapı.** 4 sektör (Asteroit Kuşağı, Mor Bulutsu, Maden İstasyonu, Ana Gemi). Her sektörde 4 dalga ve bir boss var.
  - Dalgalar tablo ile tanımlanır: formasyonlar (V, yılan, sinüs dizisi, iki yandan kıskaç), giriş zamanı, desen.
  - Sektör başında bigtext ile ad kartı, sonunda sonuç tablosu (isabet oranı, kurtarılan bonus, boss süresi).
- **Düşmanlar (8 tür):** daire, ok, mayın, kamikaze (nişan alıp dalar), taret (tavanda ya da zeminde, nişanlı atış), kalkanlı (yalnızca arkadan vurulur), bölünen asteroit, mayın bırakan.
- **Boss'lar (4):** çok parçalı metasprite, vurulabilen zayıf nokta, can çubuğu, iki ya da üç evreli atış desenleri (yelpaze, spiral, lazer perdesi).
- **Güçlendirmeler:**
  - Silah seviyesi: tek atış, çift, üçlü yelpaze, delici lazer. Ölünce bir seviye düşer.
  - Hız, kalkan (bir isabeti emer).
  - Yardımcı uydu: gemiyi izler ve ateş eder.
  - **B ile akıllı bomba:** sayısı sınırlı, ekrandaki her şeyi siler, ekran beyaz flaş yapar.
- **Puan.** Zincir çarpanı (art arda vuruşta artar, vurulunca sıfırlanır). Rekor tablosuna isim girilir (Faz 1'deki `rekor.c`). İki kez devam hakkı var.
- **Görsel.** İki katmanlı paralaks yıldızlar (ikinci raster bandı), sektöre özgü arka plan karoları (asteroit, gezegen, istasyon duvarı).
  - Gemi yukarı/aşağı giderken eğilir, motor alevi palet döngüsüyle titrer.
  - Patlamalar 4 kare ve parçacıklı, büyük patlamalarda ekran sarsılır.
- **Ses.** Sektör başına bir şarkı, boss şarkısı, güçlendirme ve bomba efektleri.
- **Hikâye.** Kısa bir giriş metni (`kutu.c`): "Galaksinin son muhafızı...". Son boss'tan sonra bitiş ekranı ve jenerik.
- Oyun `$0400`'a taşınır (LOW). Gerekirse EK veri de kullanılır.

**Bitti sayılması için**
- Testler:
  - Her sektöre doğrudan başlanabilir (test kancası).
  - Boss'un evreleri değişir ve boss yenilince sonuç ekranı gelir.
  - Güçlendirme silahı değiştirir, bomba düşmanları siler.
  - Ana döngü en yoğun dalgada bile her karede döner.
- Ekran görüntüleri: her sektör, her boss, sonuç tablosu ve rekor girişi.

---

## Faz 4: Mahalle Olimpiyatı v2 (MEHMET)

Hedef: görsellik ve tat. Fitil Arenası düzeyinde bir 1–4 kişilik parti oyunu.

**Yapılacaklar**
- **Görsel yenileme:**
  - Gökyüzü ve bulutlar, mahalle evleri.
  - Palet döngüsüyle dalgalanan seyirci tribünü, bayraklar, skor tabelası, mesafe işaretleri.
  - Gölgeli pist ve kum havuzu.
- **Sporcular.** Her oyuncunun kendi forma rengi var. Koşu 4 kare, ayrıca atlama, atış ve sevinç animasyonları. Toz ve gölge.
- **Yan yana yarış.** Koşu branşlarında 4 şerit aynı anda yarışır, kamera öndekini izler. 1 oyuncuda boş şeritlere zorluk seçimli bilgisayar rakipler girer.
- **6 branş:**
  1. 100 m (sırayla A/B'ye basmak)
  2. Engelli koşu (zamanında zıplamak)
  3. Uzun atlama (hız, çizgi ve açı göstergesi)
  4. Gülle atma (dönüş hızı ve bırakma açısı)
  5. Halter (ritimli basma ve denge çubuğu)
  6. Refleks (yeni: hakem bayrağı ve tabanca animasyonu)
- **Akış.** Başlık, oyuncu sayısı ve isimler, ardından mod seçimi: TÜMÜ ya da tek branş.
  - Her branşın önünde kısa bir tanıtım kartı (nasıl oynanır, mahalle rekoru) gelir, sonra branş oynanır.
  - Sonunda madalya dağıtılır, genel tablo gösterilir ve bayrak ve konfetili **podyum töreni** yapılır.
- **Rüzgâr göstergesi**, branş başına **mahalle rekoru** (rekor alanında saklanır) ve rekor kırılınca "YENİ REKOR!" kutlaması.
- **Spiker satırları:** kısa yorumlar ("Rüzgar arkadan!", "Faul!").
- **Ses.** Her branşa bir şarkı, tabanca ve seyirci alkışı efektleri.
- Oyun `$0400`'a taşınır (LOW).

**Bitti sayılması için**
- Testler:
  - 1 ve 4 oyuncuyla bütün branşlar baştan sona oynanır.
  - Faul, rekor kaydı ve podyum ekranı çalışır.
- Ekran görüntüleri: her branş ve tören.

---

## Faz 5: Tılsım v2: Balatro tarzı akış (MEHMET)

Hedef: oyuncunun ilk saniyeden "jokerler"i görmesi ve tanıdık "kör seç, oyna, kazan, pazar" döngüsü.

**Yapılacaklar**
- **Yer açmak (önce):**
  - Metin tabloları ve çizimler EK'e taşınır.
  - Pazar ve kazanç ekranlarının kodu EK bölgesinde çalıştırılır: EK bölgesi RAM olduğu için kod da orada çalışabilir. `game_c_ek.cfg`'ye bir EKCODE segmenti eklenir.
  - Hedef: en az 6 KB boş yer.
- **Ekran düzeni:**
  - Solda sabit **bilgi paneli**: kör adı ve hedefi, bu elin puanı (ÇİP x ÇARPAN kutuları), toplam, el ve atış hakları, altın, durak.
  - Sağ üstte **JOKER şeridi**: tılsımlar büyük kart olarak görünür (3x4 karo, nadirliğe göre renkli çerçeve), sıra numaralı.
  - Sağ altta el.
- **Kör seçimi ekranı.** Üç kör kartı yan yana: Küçük, Büyük, Bekçi. Her birinde hedef, ödül ve atlama etiketi var. Bekçi kartında lanet yazar. Eski metin haritasının yerini alır.
- **Puanlama gösterisi.** Kartlar sırayla zıplar, her biri "+çip" gösterir. Ardından jokerler **soldan sağa** tetiklenir: tetiklenen kart sallanır, altında "+4 ÇARPAN" ya da "x2" etiketi çıkar. Joker sırası önemli olduğu için pazarda ve elde jokerlerin yeri değiştirilebilir.
- **Kazanç dökümü ekranı.** Satır satır sayılır (tık sesiyle): kör ödülü, kalan eller, faiz, etiketler, toplam.
- **Pazar v2.**
  - 2 joker kartı, 1 **paket** ve 1 **kupon** satılır.
  - Paketler: parşömen paketi (3'ten 1 seç), kart paketi (desteye geliştirilmiş kart: ALTIN, CAM, TAŞ, ÇELİK), joker paketi.
  - Kuponlar: kalıcı iyileştirmeler (+1 el, +1 atış, pazara +1 yer).
- **Deste görünümü.** Kalan kartlar dökümü (renk ve sayıya göre ızgara).
- **Yeni jokerler:** 24'ten 32'ye. Kopyalayıcı, sıra etkili ve ekonomi jokerleri eklenir.
- **İlk dakika.** İlk kapıdan önce bedava bir **başlangıç jokeri** seçilir (3 kart arasından), böylece şerit ilk elde boş kalmaz. İlk koşuya özel tek satırlık ipuçları.
- **Geçişler.** Kartlar desteden kayarak dağılır, ekranlar solmayla değişir, kör ve pazar arasında perde efekti var.
- `tilsim_value` testleri ve yeni ekranların metinleri güncellenir. Aynı tohum aynı koşuyu vermeye devam eder.

**Bitti sayılması için**
- Testler:
  - Tohumlu bir koşuda kör seçimi, puanlama, kazanç dökümü, pazar ve paket açma akışı çalışır.
  - Joker sırası puanı değiştirir.
  - Kart geliştirmeleri puana doğru yansır.
  - Boyut sınırın içinde kalır.
- Ekran görüntüleri: her ekran.

---

## Faz 6: DORUK'UN YOLCULUĞU: yeni platform oyunu (MURAT)

**Hikâye.** Demirci çırağı **Doruk**, Pınarköy'de yaşıyor. Bir gece **Küf Kral** ve mantar ordusu köye çöker. Kral, **Prenses Lale**'yi Çürük Kule'ye kaçırır. Doruk babasının çekicini alır ve yola çıkar: ormandan, mağaralardan ve bulutlardan geçip kuleye varacaktır. Her dünya bir ara sahneyle (metin kutusu ve çizim) açılır. Son sahnede prenses kurtarılır, köye dönülür ve kayan jenerik akar.

**Dünyalar:** 4 dünya, her birinde 3 bölüm ve bir kale ya da boss bölümü, toplam 16 bölüm.
1. Pınar Ormanı
2. Yankı Mağaraları (karanlık geçitler, düşen sarkıtlar)
3. Bulut Köprüleri (hareketli platformlar, rüzgâr)
4. Çürük Kule (dikenler, ateş, Küf Kral ile son savaş)

**Oynanış:**
- **Hareket:** ivmeli koşu ve sürtünme. Basılı tutma süresine göre zıplama yüksekliği değişir. Kenardan düşerken kısa bir zıplama payı ve zıplama tamponu var (iyi his için).
- **Mantar düşmanlar** (özgün çizim):
  - Küfçük: yürür, üstüne basınca yassılır.
  - Zıpzıp: zıplar.
  - Dikenli Kalpak: üstüne basılmaz, çekiç ister.
  - Spor bulutu: uçar, spor tozu bırakır.
  - Kalkan mantar: basınca kabuğuna girer ve itilebilir.
  - Kafasına art arda basmak puan zinciri verir.
- **Çekiç:** B ile kısa menzilli vuruş ve kırılabilir taşlar. Bazı yerler yalnızca çekiçle açılır.
- **Toplanabilirler:** ateşböceği (100 tanesi +1 can), kalp (2 isabetlik can sistemi), çekiç kristali (çekiç dalgası fırlatır), pelerin (kısa süzülme).
- **Bölüm ögeleri:**
  - Alttan vurulunca içinden bir şey çıkan sandık-taşlar, kırılabilir duvarlar.
  - Yaylı mantar, hareketli ve düşen platformlar.
  - Kamp ateşi ara kayıt noktası olur. Bölüm sonunda köy çanı çalınır, kalan süre puana eklenir.
  - Gizli odalar.
- **Boss'lar:** her dünyanın sonunda bir boss (Dev Küfçük, Sarkıt Yarasası, Fırtına Sporu, Küf Kral). Her birinin evreli bir saldırı deseni var.

**Teknik:**
- `kamera.c` ile yatay sütun akıtma kullanılır. HUD üstte sabit (raster split): CAN, ATEŞBÖCEĞİ, PUAN, DÜNYA, SÜRE. Arkada ikinci bantla paralaks dağlar ya da mağara sarkıtları.
- **Bölümler metin dosyalarında** (`sw/games/doruk/levels/*.txt`, Kristal Ocak gibi). `tools/doruk_levels.py` bunları 16x16'lık metakarolara ve sütun RLE'ye paketler.
  - Bölüm verisi oyunla birlikte EK'e yüklenmez. Kartuştan sütun sütun okunur: `mkcart` `.ek`'ten sonra bir `.dat` ekler, oyun kendi kaydının yerini dizinden bulur.
  - Her dünya kendi karo takımını RLE'den VRAM'e yükler.
- Kahraman çizimleri çalışırken desen yuvasına akıtılır: 64 desen sınırı aşılmadan bol animasyon olur.
- **Test ve bot.**
  - `tools/doruk_sim.py` zıplama fiziğinin Python modelidir. Her bölüm için kaydedilmiş bir tuş dizisi vardır. (Depoda yok. Bu işi `tools/doruk_bot.py` ve `tools/doruk_scan.py` yapıyor: bot tuşları kare kare oyunun RAM durumundan ve bölüm metninden üretiyor.)
  - Testler her bölümü emülatörde bu tuş dizisiyle sonuna kadar oynar. Kurallar değişince model de aynı commit'te değişir.
  - Hızlı geliştirmek için ilk bölümün testi önce gelir.
- **Kayıt.** Açılmış dünyalar ve en iyi puan saklanır. Dünya haritası ekranından bölüm seçilir.
- **Ses.** Başlık teması, her dünyaya bir şarkı, boss şarkısı, ara sahne motifi ve final. Efektler: zıplama, ezme (zincirde perde yükselir), çekiç, ateşböceği, can, ölüm.
- **Başlık.** Bekleyince demo kipi 1-1'i oynar.

**Bitti sayılması için**
- 16 bölümün hepsi bot ile baştan sona emülatörde oynanır.
- Ana döngü en kalabalık sahnede bile her karede döner.
- Ara sahneler ve son sahne testten geçer.
- Ekran görüntüleri: her dünya, her boss, ara sahne ve final.

---

## Faz 7: ALTIN KANCA: yeni 1–2 kişilik oyun (MEHMET)

**Fikir.** Yer üstünde maden vinci ve yer altında altın, elmas, taş ve sürprizler.
- Kanca sarkaç gibi **hiç durmadan sallanır**.
- Oyuncu tuşu basılı tuttuğu sürece ip uzar, bıraktığı anda geri sarar. Ne kadar uzanacağını tahmin etmek oyunun özü.
- Kanca bir nesneye değerse onu kapar. Nesne ağırlığına göre yavaş ya da hızlı çekilir ve parası kasaya girer.

**Kipler:**
- **1 oyuncu:** bölüm hedefi (süre 60 saniye, hedef para).
- **2 oyuncu, KARŞILIKLI:** sol ve sağ vinç, aynı alan, aynı altınlar için yarış. İki ip birbirine çarparsa ikisi de geri sarar. Süre bitince en çok parası olan turu alır, 3 tur kazanan oyunu alır.
- **2 oyuncu, ORTAK:** aynı kasa, daha yüksek hedef.

**Nesneler:**
- Küçük, orta ve dev altın (dev altın çok ağır).
- Elmas.
- Taş (az değerli ve ağır).
- Kemik.
- Gizemli çuval: para, dinamit ya da güç.
- **Köstebek:** gezer, bazen elinde elmas taşır.
- **Patlayıcı varil:** çevresini yok eder.
- Bazı bölümlerde yer altı akıntısı nesneleri kaydırır.

**Dükkan** (bölümler arasında): satıcı karakteri, fiyatları her seferinde değişen ürünler.
- Dinamit: B ile tutulan nesneyi patlatıp ipi boşaltır.
- Güç iksiri: hızlı çekiş.
- Şans yoncası: çuvallar daha iyi.
- Elmas cilası: elmas değeri artar.
- Taş bilgisi: taşlar daha değerli.

**Dünyalar:** 3 yer altı teması (Toprak Damar, Kristal Mağara, Lav Çekirdeği). Bölüm yerleşimleri tohumla üretilir: elle yazılmış şablonlar ve rastgele dağıtım. Bölüm ilerledikçe hedef büyür.

**Görsel ve ses.**
- İp, açı kuantalı sprite zinciriyle çizilir (salınım ±60° ile sınırlı, satır başına 16 sprite sınırı gözetilir).
- Duran nesneler arka plan karosudur. Yalnızca çekilen nesne sprite olur.
- Vinçteki madenci her çekişte kolu çevirir, ağır çekişte terler. Para kazanınca rakam uçarak kasaya gider ve "çın" sesi gelir.
- Gökyüzü, yer yüzeyi ve katmanlı toprak kesiti çizilir.

**Rekor ve hikâye.** Rekor tablosu tutulur. Başlıkta kısa bir hikâye var: "Dede'nin eski madeni".

**Bitti sayılması için**
- Testler (sabit tohumla):
  - Doğru kareye basılınca kanca altını yakalar ve para artar.
  - Ağır nesne yavaş çekilir.
  - 2 oyunculu kipte iki ip çarpışır.
  - Dükkanda satın alma çalışır, bölüm hedefi geçilir ve OYUN BİTTİ ekranı gelir.
  - Ana döngü her karede döner.
- Ekran görüntüleri: 1 oyuncu, 2 oyuncu, dükkan, bölüm sonu.

---

## Faz 8: Ortak cilalar, bütün oyunlar (MURAT ve MEHMET)

Küçük ama çok sayıda iş. Beğenilen oyunlarda mekaniğe dokunulmaz.
- **Ortak duraklatma menüsü** (`durak.c`), **rekor tablosu ve isim girişi** (`rekor.c`) ve ekran geçişleri (`k_fade`) bütün oyunlara girer:
  - Blok Yağmuru, Fitil, Kristal, Koridor, Tılsım.
  - Kristal'in mevcut kaydı korunur.
- **Blok Yağmuru:**
  - Rekor tablosuna isim girilir.
  - "DÖRTLÜ" ve seviye geçişinde bigtext ile kısa kutlama.
  - Başlıkta bekleyince demo oyun açılır.
- **Fitil Arenası:**
  - Oyuncu başına toplam galibiyet sayısı tutulur ve launcher'da görünür.
  - Ayrıca küçük bir ayar: tur sayısı seçimi (3 ya da 5).
- **Koridor 64:** ortak duraklatma, rekor ve başlıkta bigtext.
- **Bütün oyunlarda:**
  - Esc ve Select+Start davranışı aynı olur.
  - Başlık ekranlarında oyunun kendi tuşları yazılır.
  - 7-segment göstergede puan ve LED'lerde can, ortak bir yardımcıyla gösterilir.
- **Launcher kartları** bütün oyunların rekorlarını gösterir (Faz 2 ile birleşir).

**Bitti sayılması için:** bütün oyunların testleri geçer, her oyundan menüye dönüş ve rekor kaydı denenir.

---

## Faz 9: Belgeler ve son kontrol (ŞEF)

- README baştan AMIRAL 64 adıyla güncellenir:
  - Açılış ve menü bölümleri.
  - İki yeni oyun.
  - Değişen oyunlar.
  - Kartuş biçimi (16 kayıt, sıkıştırma).
  - Yeni kütüphane parçaları.
- TUSLAR.md, `docs/boyutlar.md` ve `tools/docshots.py` ile bütün ekran görüntüleri güncellenir.
- Bölüm 9'daki "kartta yapılacak testler" listesi yeni oyunlarla genişletilir.
- Son kontrol:
  - `make -C sw test` (tam).
  - `tests/run_tests.sh sim` (GHDL, hafif).
  - `make -C sw ses-dinle` ile yeni şarkıların WAV'ları.
- Sentez yapılmaz. Karta yükleme ve kartta dinleme kullanıcıya kalır.

**Bitti sayılması için:** bütün testler geçer, belgedeki her ekran görüntüsü güncel sürümden alınmıştır.

---

## Onaydan sonra

Onay gelince ŞEF iki çalışana Dalga 1'i başlatır: MURAT Faz 1'e, MEHMET Faz 3'e geçer. Fazlar bu sırayla, soru sorulmadan ilerler. Her faz kendi commit'idir ve ŞEF'in kontrolünden geçmeden `main`'e girmez.
