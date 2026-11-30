# Faz 4: Mahalle Olimpiyati v2 (MEHMET) ilerleme

Dal faz4-olimpiyat (faz3-yildiz uzerinden). Kurallar: rekor.h slot 5, ortak fade/kutu/durak/k_flash, LOW (game_c_low.cfg, gerekirse
game_c_ekc.cfg gibi EK), metin satirlari arasi >=1 bos satir, yazilar kenardan >=1 karo icerde, T=olimpiyat ile test.
Yildiz v2'den ogrenilenler: statik yerel degiskenler + dogrudan OAM yazimi hizli; sprite deseni 64 sinirli; test degiskenleri global olmali;
EK yuklemesi k_ek_yukle(); testte load_low("olimpiyat"); sizes.py LOW listesine ve Makefile LOW_GAMES/CART_GAMES ":0400"/RLE_GAMES eklenmeli.

## Durum
- [x] tools/art/olimpiyat_art.py yazildi ve onizlendi (/tmp/ol_prev.png): gokyuzu, bulut, 3 ev, tribun+kalabalik (4 kare, palet donusumu icin),
      bayrak, pist/serit/kum/cim/bitis/isaret karolari, HUD karolari, sporcu (kosu 4 kare, atlama, atis, halter, sevinc) + toz, golge, konfeti,
      madalya, podyum, tabanca. Dort forma paleti r1-r4 (8-11). art.txt HENUZ repoya yazilmadi (eski main.c eski adlari kullaniyor):
      yeni main.c ile birlikte `python3 tools/art/olimpiyat_art.py sw/games/olimpiyat/art.txt` calistirilacak.
- [ ] 100 m yan yana yarisi + kamera (4 serit, bilgisayar rakipler)
- [ ] engelli, uzun atlama, gulle, halter, refleks
- [ ] akis (baslik, isimler, mod, tanitim kartlari), podyum toreni, rekor slot 5, spiker, muzik, testler (1 ve 4 oyuncu), ekran goruntuleri

## Durum 2026-11-30 (son)
- [x] olimpiyat main.c yeniden yazildi (LOW, 30959/31744): 6 brans (100 m, engelli, uzun atlama acili, gulle, halter, refleks), yan yana 4 serit + kamera
      (kamera.h), 1 oyuncuda bilgisayar rakipler (kolay/normal/zor), podyum + konfeti, rekor slot 5 (toplam puan), brans rekoru (RAM), faul, ruzgar,
      spiker satiri, fade/k_flash, muzik (gulle/halter/podyum eklendi). Test: T=olimpiyat 21 gecti (dbg_auto/dbg_ev kancalari).
- [ ] eksik/sonra: oyuncu isimleri ekrani (yok, renk adlari var), durak.h pause menusu (kullanilmadi, yer yok), brans basina kalici rekor (yalniz RAM),
      sevinc/atis animasyonlari basit, gorsel cilalar (podyum yazilari pist ustunde mavi seritli).
