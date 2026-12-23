# Kabin oranları ve derzler (23.12.2026)

Minibüs, SUV, crossover, kamyonet, Japon ve Amerikan gövdelerinde kabinin karikatür gibi durması ve derzin lambaları bölmesi üzerine yapılan düzeltmeler.

![Önce ve sonra](once_sonra.jpg)

## Neden karikatür gibi duruyordu

Gövde ölçüleri (boy, en, yükseklik, dingil mesafesi, cam yüksekliği) kalıpların alındığı gerçek araçlara yakın. Ortografik yan görünüşte Japon ve Amerikan kalıpları gerçek araç oranında. Karikatür hissini şunlar veriyordu:

1. **Akvaryum camı:** yan camlar %50, ön cam %30 opaklıkta ve renksizdi; içi aydınlık kabin cam bir kutu gibi görünüyordu. Gerçek otomobil camı hafif yeşil-gri tonludur ve ışığın yaklaşık %70'ini geçirir; SUV, minibüs ve arazi araçlarında ön kapılardan geride yaklaşık %20 geçiren koyu (privacy) cam vardır.
2. **Pikap kabini:** "Çift kabin" kalıbının tavanı 1,24 m'de bitiyor ve arka duvarı eğik iniyordu; kabin tek sıralı gibi kısaydı.
3. **Rastgele küçülen tavan:** ön cam, direk ve bagaj sürgüleri ile ikinci kalıp karışımı aynı yöne gidince tavan kalıbın %64'üne kadar kısalıyor, uzun gövdede küçük bir kabarcık kalıyordu.
4. **Küçük far ve ızgara:** kamyonet, minibüs ve arazi araçlarının yüksek burnunda rastgele seçilen küçük far ve ızgara geniş, boş bir yüz bırakıyordu.

## Ne değişti

- Yan cam %64, ön cam %40 opak ve hafif yeşil-gri tonlu. SUV, minibüs ve arazi araçlarında arka kapı, arka yan ve arka cam `Glass_Privacy` (%86).
- Pikap kalıbında tavan arka duvara kadar uzadı (1,46 m), arka duvar dik. Kabin artık iki sıralı.
- Tavan boyu kalıbın verdiği boyun %84–122'si arasında tutuluyor. 120 rastgele araçta en kısa tavan kalıbın %64'ünden %80'ine çıktı.
- Yüksek burunlu sınıflarda far ölçüsü 0,70–1,00, ızgara genişliği 0,35–0,90, ızgara yüksekliği 0,45–0,95 arasından seçiliyor. Bu seçim kendi sayı akışından yapılıyor; aracın geri kalanı aynı tohumla aynı kalıyor.

## Derzler

`tools/seamtest` her takılan parçayı (far, stop, ızgara, tampon parçaları) gövdeyle mi, yoksa açılan bir panelle (kapı, kaput, bagaj) mi hareket ettiğine göre ayırıyor. Parçanın deriye değen noktalarının fazlası başka türlü hareket eden bir panelin üstündeyse araç hata veriyor.

- Far, ızgara ve tampon parçalarında 300 araçta derz üstünde parça çıkmadı.
- Sorun yalnız stoplardaydı: bagaj kapağının yan derzi 300 aracın 183 stopunda bir odanın içinden geçiyordu.
- Stop artık derz iki odanın arasına düşecek kadar yana kayıyor. Tek oda çok genişse lamba bütünüyle çamurluğa ya da kapağa geçiyor, gerekirse biraz daralıyor. 300 araçta bölünen oda 183'ten 0'a indi.

![Stop ve bagaj derzi](stop_derz.jpg)

## 40 araç (tohum 1001–1040), sonra

![Önden](k2_on.jpg)
![Yandan](k2_yan.jpg)
![Arkadan](k2_arka.jpg)

## Testler

`ctest` 8/8, `reptest` 0 fark, `gensweep` 108 araç 0 hata, `seamtest` 300 araç 0 derz hatası, `tailtest` LOD1 2651 stoptan 50 kesişme (önce 69).
