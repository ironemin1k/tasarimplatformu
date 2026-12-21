# Örnek modüller: bir far, bir ızgara ve gövdedeki yuvaları

Bu klasör, gövdelerin far ve ızgara yuvalarına takılacak iki örnek modül ve gövdenin bu yuvalar için açması gereken oyukları içerir. Ana kütüphaneye (`valtorre.vkit`) ve gövdelere dokunmaz; evdeki yeni gövde üretimine eklenmek için hazırlandı.

Modüller gövdenin **içine** oturur, üstüne yapıştırılmaz: far yaklaşık 20 cm, ızgara 13,5 cm derin. Gövde yüzeyi yuvada kesilir, kesik kenar içe döner ve arkasında modülü saran bir oyuk (far tası, ızgara kanalı) vardır. Far çarpışmada düşerse arkada boya duvarı değil, bu koyu oyuk görünür.

Karıştırılabilir far kataloğu ve tohumdan far üreten araç: [far_uretici/](far_uretici/README.md).

12 far şekli (çapraz, bumerang, dikey, yuvarlak...), içi boş kabukları ve ayarlanabilir iç parça kütüphanesi, Blender paneliyle: [far_atolyesi/](far_atolyesi/README.md).

![Far gövdedeki yuvasında](img/far_yuvada.jpg)
![Far sökülmüş: gövdedeki oyuk](img/far_sokuk.jpg)

![Far, kapalı](img/far.jpg)
![Far, gündüz farı, kısa far ve sinyal yanık](img/far_yanik.jpg)
![Izgara](img/izgara.jpg)
![Sol far, aynalanmış sağ far ve ızgara, burundaki yerlerine yakın dizilmiş](img/on_dizilim.jpg)

## İçerik

| Dosya | Ne |
|---|---|
| `glb/headlamp_L.glb` | Sol far. Sağ far bunun Y'de aynalanmışı. |
| `glb/grille.glb` | Izgara (simetrik, tek parça). |
| `glb/bay_headlamp_L.glb` | Gövde tarafı: sol far oyuğu (far tası) ve içe dönen kenarı. |
| `glb/bay_grille.glb` | Gövde tarafı: ızgara oyuğu. |
| `bays.json` | İki yuvanın kesim çizgisi (nokta nokta), boşluk ve oyuk derinliği. |
| `blender/valtorre_moduller.blend` | İkisinin Blender sahnesi, değiştirmek için. |
| `blender/build_modules.py` | İkisini sıfırdan kuran kod. Her ölçü burada. |
| `blender/check_modules.py` | Topoloji ve kesişme ölçümü (sonuç: `olcum.md`). |
| `blender/render_modules.py` | Buradaki görüntüleri çıkaran kod. |
| `img/` | Yakın plan görüntüler (Cycles). |

Yeniden kurmak (Blender 4.2 ve üstü, ya da `pip install bpy`):

```
blender -b -P blender/build_modules.py -- cikti
blender -b -P blender/check_modules.py -- cikti/valtorre_moduller.blend olcum.md
```

## Far

Ölçüler: 565 mm uzun, en yüksek yerinde 117 mm, arkaya 199 mm derin. Dış ucu 105 mm geriye yatık; dış camı yatayda bu yatıklığı, dikeyde hafif bir kavisi izliyor.

| Parça | Malzeme | Ne |
|---|---|---|
| `Headlamp_Lens_L` | `Glass_Lamp_Outer`, kenarda `Lamp_Frit` | 3 mm kalın dış cam. Kenarları yuvarlatılmış; iç yüzünün kenarında siyah baskı bandı gövde flanşını gizliyor. |
| `Headlamp_Housing_L` | `Lamp_Housing`, arka yüz `Lamp_Bezel` | 2 mm et kalınlıklı gövde. Ön flanşı dış camın 1,5 mm içinde kalıyor; camın kenarındaki siyah baskı onu gizliyor, gövdenin kesik kenarı da cama kadar gelebiliyor. |
| `Headlamp_Proj1_L_*` | `Lamp_Reflector`, `Lamp_Shroud`, `Glass_Projector` | Kısa far projektörü: krom çanak, kademeli saten halka, düz-dışbükey cam mercek. |
| `Headlamp_Proj1_L_Emitter` | `Lamp_Low` | Kısa far ışık kaynağı. |
| `Headlamp_Proj2_L_*` | aynı | Uzun far projektörü; ışık kaynağı `Lamp_High`. |
| `Headlamp_Matrix_L`, `Lamp_High_Matrix_L` | `Lamp_Reflector`, `Lamp_High` | Dört hücreli matris uzun far sırası. |
| `Lamp_DRL_L` | `Lamp_DRL` | Tek parça ışık kılavuzu. Alt orta noktadan başlıyor, dış ucu dolaşıp üst kenar boyunca içe dönüyor; içe açık bir köşeli ayraç biçimi. |
| `Lamp_Turn_Front_L`, `Headlamp_TurnCarrier_L` | `Lamp_Turn_Front`, `Lamp_Black` | 11 amber LED, siyah taşıyıcı şeritte. Sıralı yanmaya uygun: LED'ler içten dışa sıralı. |

## Izgara

Ölçüler: 910 mm geniş, 226 mm yüksek, 150 mm derin. Üstte daralan, köşeleri 36 mm yuvarlatılmış bir yamuk. Planda burun kavisini izliyor, uçlarda 80 mm geriye kıvrılıyor.

| Parça | Malzeme | Ne |
|---|---|---|
| `Grille_Frame` | `Grille_Frame` | Koyu krom çerçeve, 13 × 24 mm yuvarlatılmış kesit, tek kapalı halka. |
| `Grille_Blades` | `Grille_Blade` | 7 saten siyah yatay kanat, 5 × 24 mm kesit. 20° yukarı bakıyorlar, ortada öne doğru hafif bir V yapıyorlar. |
| `Grille_Backer` | `Grille_Backer` | Kanatların 45 mm arkasında mat siyah plaka. Içeri bakışı kesiyor. |
| `Grille_Emblem`, `Grille_EmblemRing`, `Grille_EmblemPlate` | `Emblem`, `Emblem_Enamel` | Valtorre amblemi: marka klasöründeki SVG'nin üç çubuğu, krom, aralarında 0,8 mm oluk. Koyu yeşil emaye oval plaka ve krom çerçeve. |

Tasarım özgün: bilinen bir markanın ızgarasından alınmış bir şekil (elmas desen, böbrek, altıgen tek çerçeve) yok.

## Ölçüm

`blender/check_modules.py` her parçayı Blender'ın değiştiricileri uygulanmış hâliyle sayıyor. Ayrıntı `olcum.md` içinde.

| | Far | Izgara |
|---|---|---|
| Üçgen | 41.536 | 36.708 |
| Açık kenar / çok yüzlü kenar | 0 / 0 | 0 / 0 |
| Alansız yüz / ters yüz | 0 / 0 | 0 / 0 |
| Birbirini kesen parça çifti | 0 | 0 |
| En küçük aralık | 0,5 mm (matris ışık kaynağı ↔ çanağı) | 1,2 mm (amblem halkası ↔ plaka) |

- Her yüzey düzenli bir dörtgen ızgarası, süpürme ya da döndürme yüzeyi olarak kuruldu. Boolean işlemi, tek noktadan yelpaze dolgu ya da uzun ince üçgen yok; kenarlar sık örneklendiği için tırtık çıkmıyor.
- Dış cam gövdeye ve içindeki hiçbir parçaya değmiyor: far gövdesinin flanşına 1,1 mm, en yakın iç parçaya (projektör camı) 5,6 mm uzakta.
- Gölgelendirme yumuşak, belirli açının üstündeki kenarlar keskin: camda 60°, krom ve saten parçalarda 40–50°. glb bu keskin kenarları ayrı köşe olarak taşıyor.

## Gövdedeki yuva (oyuk)

![Izgara gövdedeki yuvasında](img/izgara_yuvada.jpg)

Gövde her yuvada üç şey yapmalı:

1. **Kesim:** Gövde yüzeyi `bays.json` içindeki kesim çizgisinden kesilir. Çizgi, farın dış camının kenarından 3,4 mm, ızgara çerçevesinin dış yanından 3,5 mm dışarıda; gövdeyle modül arasında eşit bir ince boşluk kalıyor (evdeki gövdelerdeki 4,5 mm'lik panel aralığına yakın). Far çizgisi 180, ızgara çizgisi 225 nokta.
2. **İçe dönen kenar:** Kesik kenar gövde rengiyle yaklaşık 4,5 mm (farda) ve 6 mm (ızgarada) içeri kıvrılır. Böylece boşluktan bakınca sacın kalınlığı görünür, kâğıt gibi ince bir kenar görünmez.
3. **Oyuk:** Kenarın arkasından modülü saran koyu, mat bir cep başlar. Far tası 206 mm, ızgara kanalı 135 mm derin. Cebin duvarı far gövdesinden en az 2,7 mm (önde) ile 6,5 mm (arkada), ızgaranın arka plakasından 8 mm uzakta.

`bay_headlamp_L.glb` ve `bay_grille.glb` bu kenarla cebin hazır hâli. İlk bandı `Body_Paint`, gerisi `Bay_Liner` malzemesinde ve yüzleri cebin içine bakıyor (tek yüzlü çizim için). Ön halkası tam olarak kesim çizgisi: gövdedeki deliğin kenarına bu halka kaynatılınca yuva kapanır. Sağ far için cep de aynalanır.

| | Far yuvası | Izgara yuvası |
|---|---|---|
| Üçgen | 7.380 | 6.525 |
| Modülle kesişen üçgen çifti | 0 | 0 |
| Modüle en yakın aralık | 2,7 mm | 1,7 mm |
| Derinlik | 206 mm | 135 mm |

Hasar için: cebin arkasına gerçek araçtaki gibi radyatör paneli ve far bağlantı ayağı gibi kaba bir iç yapı eklenebilir. Bu örnekte cep kapalı, arkası koyu astar.

## Oyuna ve yeni gövdelere takmak

**Eksen ve başlangıç noktası:** Valtorre filosuyla aynı. Blender'da 1 birim 1 metre, +X ileri, +Z yukarı, +Y aracın solu. glb'de glTF düzeni geçerli: +Y yukarı, +Z aracın solu, −X ileri. Her modülün başlangıç noktası, gövde yüzeyindeki yuva açıklığının ortası; modül bu noktanın arkasında (−X) duruyor. Kök düğümler `MOD_Headlamp_L` ve `MOD_Grille`. Kök düğümlerin özel alanları glb'de "extras" olarak var: `module`, `bay`, `mirror_for_right`.

**Yuvaya oturma:** Dış camın ön yüzü yuvanın yüzeyi sayılıyor. Far için açıklığın sınırı Y −0,28…+0,28, Z −0,05…+0,055 (dış uçta daralıyor). Izgarada çerçeve dış kenarı Y ±0,455, Z ±0,113. Yuvaya ölçeklenirken X, Y ve Z ayrı ayrı ölçeklenebilir: üç eksende aynı oranla ölçeklemek hiçbir parçayı birbirine sokmaz. Eksenleri ayrı ölçekleyeceksen aradaki fark %3'ü geçmesin, çünkü en yakın iki parça arası 0,5 mm.

**Sağ far:** Aynı mesh, Y'de −1 ölçekli. Üçgen sırası da ters çevrilmeli (glTF yükleyicilerinin çoğu negatif ölçekte bunu kendisi yapıyor; kütüphanedeki `MODF_MIRRORED` da bunun için).

**Lambalar:** Her lamba işlevi ayrı bir malzeme, filodaki `lights.py` ile aynı adlarla: `Lamp_DRL`, `Lamp_Low`, `Lamp_High`, `Lamp_Turn_Front`. Hepsi dosyada kapalı (ışıma 0). Her malzemenin `lamp_on` özelliği, yanık hâldeki ışıma gücünü taşıyor; glb'de malzeme "extras" alanında. Kapalıyken glb ışıma rengini yazmadığı için renkler burada:

| Malzeme | Işıma rengi (doğrusal) | `lamp_on` |
|---|---|---|
| `Lamp_DRL` | 1,00 0,97 0,92 | 25 |
| `Lamp_Low` | 1,00 0,96 0,90 | 40 |
| `Lamp_High` | 0,92 0,95 1,00 | 55 |
| `Lamp_Turn_Front` | 1,00 0,42 0,02 | 28 |

**Evdeki gövde üretimine eklemek:** Evdeki Claude Code oturumunun kurduğu modül sistemi (`KMod`, `MS_HEADLAMP`, `MS_GRILLE`, `BAY_HEADLAMP`, `BAY_GRILLE`, `MODF_MIRRORED`) GitHub'da değil. Bu yüzden bu modüller ona göre tahminle hazırlandı. Evde `git pull` yaptıktan sonra o oturuma şunu yazman yeterli:

> `moduller_ornek/` klasöründeki far ve ızgarayı yeni gövdelere ekle. Şu an modüller gövdenin üstüne konuyor, gövdede oyuk yok; bunu değiştir:
> 1. Her gövdede `BAY_HEADLAMP` ve `BAY_GRILLE` yamasını `moduller_ornek/bays.json` içindeki kesim çizgisinden kes (modülün ölçeği ve yeriyle aynı dönüşümü uygula; sağ far için Y'de aynala).
> 2. Deliğin kenarına `bay_headlamp_L.glb` ve `bay_grille.glb` cebini kaynat: cebin ön halkası kesim çizgisiyle aynı noktalar.
> 3. `headlamp_L.glb`'yi `MS_HEADLAMP` (`MODF_MIRRORED` ile sağ-sol), `grille.glb`'yi `MS_GRILLE` modülü olarak ekle. Başlangıç noktaları yuva açıklığının ortası, +X ileri. Modülü parçalarına ayırmadan bütün olarak ölçekle.
> 4. Tarama testini tekrar koş; cep ile modül, cep ile gövdenin geri kalanı arasında kesişme olmamalı.
> Ayrıntı `moduller_ornek/README.md` içinde.

## Bilinen sınırlar

- Doku (texture) yok; her şey malzeme rengiyle. Gerçek farlardaki ince desenler (iç maskede çizgiler, camda optik desen) yok.
- LOD yok. Kütüphaneye girerken `kitbuild` diğer parçalar gibi 4 LOD'a indirir.
- Yuvaya oturma tahmini: evdeki yuva yamalarının gerçek biçimi bilinmediği için far yüzeyi ve kesim çizgisi genel bir burun kavisine göre kuruldu. Gövdenin o noktadaki yüzeyi çok farklı kavisliyse dış cam ile gövde arasında birkaç milimetrelik fark kalabilir; o zaman kesim çizgisi gövdenin gerçek yüzeyine izdüşürülerek kesilmeli.
- Görüntülerdeki yeşil gövde parçaları (`Mock_Body_*`) yalnızca görüntü için; dışa aktarılmıyor.
