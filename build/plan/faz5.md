# Faz 5: Tilsim v2 (MEHMET) ilerleme

Dal faz5-tilsim (faz4-olimpiyat uzerinden). Kural: metin satirlari arasi >=1 bos satir, kenardan >=1 karo; T=tilsim ile test; tilsim_value testleri korunur.

## Durum
- [x] Yer: EKC (game_c_ekc.cfg): resimler, metin tablolari, pazar/harita/kazanc/baslik kodu EK'te -> oyun alani 21.7 KB / 31.7 KB (10 KB bos), EK 12.7 KB / 17 KB.
- [x] Sol sabit bilgi paneli (hedef, skor, el, atis, altin), sag ustte JOKER seridi: tilsimlar 4x4 karo buyuk kart (siyah=siradan, altin=nadir,
      parlak=kullaniliyor), siralama numarali; bos yuvalar kart arkasi; tilsim aciklamasi (karti secince) 15. satirda; pazarda 22. satirda.
- [x] Ilk dakika: ilk kapidan once 3 tilsim arasindan bedava baslangic tilsimi (TILSIM SEC ekrani, tohumdan deterministik; KOR destesi atlamaz? -> ncharm==0 ise sorar).
- [x] Kor secimi: eski harita zaten 3 kor karti (Kucuk/Buyuk/Bekci, hedef, odul, atlama etiketi). Satir araliklari duzeltilecek.
- [x] Testler: tilsim bolumu yeni ekrana uyarlandi (BASLANGIC TILSIMI secimi), T=tilsim,muzik,launcher yesil.
- [x] Kazanc dokumu ekrani (tally: kapi odulu, kalan el, faiz, tilsim, toplam; tik sesi; A ile devam), testte tilsim_kazanc.png
- [ ] Puanlama gosterisi (kart zipla, joker sirayla sallanma + etiket), pazar v2 (paket/kupon), deste gorunumu, 8 yeni joker (32'ye),
      joker siralama degistirme, gecis efektleri (k_fade), satir araliklari (kor secimi, harita, pazar), ekran goruntuleri.

## Durum 2 (ŞEF'in 5 maddesi)
- [x] Kenarlar: oyun ekraninda ust satir 1. satir/2. sutun, ipuclari kisaldi ve 2 sutun iceride (SHIFT SEC / CTRL SIRALA  YUKARI JOKER); harita ve pazar ust satiri hala 0. satirda (panel sirasi nedeniyle) -> kaldi.
- [x] DESTE sayisi sag altta kart yigini simgesi yaninda; ok ustune binmiyor.
- [x] Joker seridi basligi "JOKERLER n/5", bos yuvalar soluk cerceve, isimler <=5 harf (SONSOZ/HAZINE/KARTAL/RUZGAR yeniden adlandirildi: FINAL/KASA/EL+/ATIS+).
- [x] Puanlama: tetiklenen joker kartinda parlar, altinda "+4 CARPAN" / "X2 CARPAN" / "+30 CIP" etiketi + ucan sayi; jokerler soldan saga (testte sira etkisi: ILK/ATES). Kart SALLANMASI yok.
- [x] Puan alani: elin ustunde buyuk CIP ve CARPAN kutulari, "PUAN = n" satiri.
- [x] 6 yeni joker (ILK, SON, BOL, ESKI, BANKA, YILDZ) -> 30 joker (hedef 32). Testler: T=tilsim 16 gecti.
- [ ] Kalan: pazar v2 (paket/kupon), deste gorunumu, 2 joker daha, kart sallanmasi, kor haritasi satir araliklari, gecis efektleri (k_fade), ekran goruntuleri (tilsim_kazanc.png, tilsim_scored.png guncel).
- [x] Pazar kuponu (1/3 sansla parsomen yerine): EKSTRA EL / EKSTRA ATIS / KASA (+2 altin) kalici, her kapida; alti 6 altin. Paket (3'ten 1 sec) ve deste gorunumu KALDI.

## Durum 3 (devam oturumu)
- [x] Puanlama: tetiklenen joker karti 1 karo saga/sola sallanir (kenar kartlar yalniz iceri), etiket altinda sabit; oynanan kartlar sayilirken yukari ziplar (adim 6).
- [x] Gelistirilmis kartlar (kart paketi): ALTIN (+30 cip, +1 altin), CAM (X2 carpan, 1/4 kirilir, desteden gider), TAS (rank 15: sira/renk yok, +50 cip, hep sayar), CELIK (elde kalirsa X1.5). Kart baytinda bit 6-7 = gelistirme, TAS = rank 15; desteye `xcard[12]` eklenir (tohum akisi, paket yokken degismez).
- [x] Pazar v2: 3. yer = paket (parsomen/kart) ya da 1/3 kupon. Paket secim ekrani (3'ten 1). Karar: "2 joker + paket + kupon" 4 panel ekrana sigmadigi icin paket ve kupon ayni (3.) yeri paylasir.
- [x] 2 yeni joker: KOPYA (sagdakinin puanlama etkisini kopyalar), FAIZ (faiz siniri +5) -> 32 joker.
- [x] Deste gorunumu: oyunda ASAGI tusu; renk (satir) ve sayi (sutun) izgarasi, kalan/ozel kart sayisi.
- [x] Satir araliklari: kor haritasi ve pazar ust satiri 1. satirda (top_line), harita panelleri bosluklu, uzun kor aciklamalari bolunur (text_wrap).
- [x] Gecis efektleri: k_fade_out/in (6 kare) kor haritasi, el, kazanc, pazar, paket, deste.
- [x] Ekran goruntuleri sw/build/shots/: tilsim_title, _start, _map, _hand, _scored_charm (joker etiketi), _kazanc, _shop, _pack, _deck. Testler: 28 gecti (T=tilsim).
- Not: Faz 4 main'e girmedi (ŞEF hash vermedi), rebase yapilmadi. build/plan/faz4.md calisma agacindaki degisiklik bana ait degil, commit'lenmedi.
