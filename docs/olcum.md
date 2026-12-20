# İç içe geçme ölçümü

Araç: `tools/isect_kit.cpp` (`build/isect_kit valtorre.vkit [gövde#] [--visible]`). Ölçüm tarihi: 20 Aralık 2026, bu depodaki `valtorre.vkit`.

## Yöntem

- Araç LOD0'da kurulur; her "parça/malzeme" (ör. `Body/Chrome`, `Door_F_L/Paint_LUC`, `WFL:Rim/...`) ayrı bir nesne sayılır.
- İki üçgen, farklı nesnelerdeyse, ortak köşeleri yoksa ve birinin kenarı ötekinin içinden 0,5 mm'den fazla geçiyorsa **kesişen çift** sayılır.
- "Dışarıdan görünür": kesişme noktası, aracın çevresindeki 96 yönden en az birinde en öndeki yüzeyde mi (camlar ve far camları saydam sayılır).
- Her gövde üç hâlde kurulur: fabrika, bütün oran ayarları en üstte (ön/arka çıkıntı, dingil, genişlik, tavan, yerden yükseklik, jant çapı, dışa açıklık), hepsi en altta. Ayrıca 12 jantın her biri takılır.

## Sonuç

| Gövde | Uçta yeni temas eden parça çifti | Bunların görünen noktası | Lastik–gövde görünen | Jant–kaliper (12 jant) |
|---|---|---|---|---|
| Sferza | 1 (far camı – kısa far) | 14 | 0 | 0 |
| Gemma | 0 | 0 | 0 | 0 |
| Ondina | 0 | 0 | 0 | 0 |
| Lucerna | 1 (stop kromu – stop camı) | 47 | 0 | 0 |
| Solenne | 0 | 0 | 0 | 0 |
| Sovrana | 1 (ön kapı üstü – tavan döşemesi) | 2 | 0 | 0 |
| Rocca | 1 (arka kapı camı – tavan döşemesi) | 4 | 0 | 0 |
| Corteo | 1 (çamurluk içi – kabin halısı) | 0 | 0 | 0 |
| Strale | 0 | 0 | 0 | 0 |

"Yeni temas eden çift", fabrika arabada hiç değmeyen ama ayar en uçtayken değen parça çiftidir. Hepsi fabrika hâlinde birbirine çok yakın duran yüzeyler; sürgüler en uçta değilken görülmediler.

İlk sürümde (formülle üretilen) aynı sayım, ayar değiştirmeden fabrika hâlinde araç başına 13.900–22.800 kesişen çift ve 1.700–3.000 dışarıdan görünen nokta veriyordu; iç mekân arka jantların, cam çıtaları kaportanın içindeydi.

## Modellerin kendi dikişleri

Elle kurulmuş modellerde parçaların bilerek birbirine gömüldüğü yerler var: krom cam çıtaları gövde sacına, kapı iç kaplaması kapı sacına, ızgara çıtaları ızgara tabanına oturuyor. Bu sayım bunları da kesişme olarak görüyor (fabrika hâlinde araç başına 13.700–33.200 çift, 3.300–14.800 görünen nokta; en çok Lucerna'da krom–boya ve kapı sacı–kapı iç kaplaması). Yakın plan görüntülerde ([yakin_plan.png](img/yakin_plan.png)) bunlar temiz birleşim çizgisi olarak görünüyor, ama hepsi tek tek incelenmedi.
