# Far montajı ve gövde kontrolleri

Windows x64 üzerinde MSVC Release derlemesiyle 17 hazır şablonu ve 6 rastgele farı dosyadan yükleyip araca taktık. Her farı 9 hazır gövde, aynı 9 gövdenin çalışma anında üretilen hali ve gizli farlı Klasik muscle üzerinde ölçtük.

| Kontrol | Kapsam | Sonuç |
|---|---|---|
| [Far geometrisi](lamptest.txt) | 17 şablon, 50 rastgele, 16 karışım | 83 far, 0 hata. Kısa far ve dosya geri okuma kontrolleri geçti. |
| [Araç üzerinde iki taraf](isect-farlar.txt) | 23 far × 19 araç, LOD0 | 437 montajda 4.332 parça çifti, 0 far kesişmesi |
| [Kesim hattı](isect-farlar.txt) | Sağ ve sol toplam 384.256 nokta | En büyük sac açıklığı 0,00000 mm, en büyük ayna sapması 0,01955 mm |
| [Tam araç](fittest.txt) | 26 tasarım ve 1 rastgele araç, LOD1 | 0 takılamayan, 0 kesişen araç |
| [Gövde ayarları](sweep.txt) · [CSV](sweep.csv) | 9 × 71 ayar, LOD2 | 639 denemede 0 hata, 0 yeni kesişme. En büyük derz açılması 0,071 mm. |
| [Jantlar](isect-govdeler.txt) | 9 gövde × 24 jant | 216 kombinasyonda tekerlek–gövde ve jant–kaliper kesişmesi 0 |
| [CTest](ctest.txt) · [Editör](editor.txt) | 8 otomatik test, editörde kaydetme, yükleme ve dışa aktarma | 8 test geçti, 17 şablon kuruldu |

## Kesim ve ayna simetrisi

Blender üreticisi her gövdenin `*.bays.json` dosyasına 5 × 5 noktalı `BAY_HEADLAMP` yüzeyini yazar. `kitbuild` bu alanı `valtorre.vkit` içine alır. Çalışma anında üretilen gövde kendi yüzeyini hesaplar. Kesim çizgisini seçilen farın `buildLamp` çıktısındaki `cutLines` belirler.

`isect_kit --lamps` saklanan tariften kurulan her parçanın iki tarafta da bulunmasını, X simetrisini ve sağdaki üçgen sırasının ters çevrilmesini kontrol eder. `Bay_Headlamp_L` ile sağ eşinin kesim noktalarını boyalı sacın üçgenlerinde kullanılan köşelerle karşılaştırır. Açıklık ve simetri için sınır 0,1 mm. Farın iç parçaları dahil farklı parçalar arasındaki üçgen geçişleri için eşik 0,2 mm. Ortak kenara oturma ve düzlem içinde temas bu tanıma girmez.

Genel `--visible` ölçümü her malzemeyi ayrı sayar. Fabrika gövdelerinde üst üste gelen yüzeyleri de kaydeder. En yüksek ayarda Sferza ve Solenne arka jantlarında krom ile ana malzeme, Strale stoplarında ışık ile kırmızı cam arasında ek temaslar var. Bunların her biri aynı parçanın iki malzemesi arasında. `sweep` ince üçgenleri ve mevcut katmanları ayrıca kaydeder. Sıfır kesişme sonucu yukarıdaki parça grupları ve test edilen ayarlar için geçerlidir.

## Editörde kontrol

![Far sekmesindeki LED sedan farı](atolye.png)

![İki farın üretilen gövdeye montajı](takili.png)

Klasik muscle üzerindeki tam genişlikli ızgara kendi farlarını içeriyordu. **Araca tak** ile seçilen far bu yüzden görünmüyordu. Artık bu işlem ayrı far yuvalarına izin veren Gömülü Muscle ızgarasını seçiyor. İşlem geri alınabiliyor. Aşağıdaki iki görüntüde kamera ve far tarifi aynı.

| Önce | Sonra |
|---|---|
| ![Önce](hidden-before.png) | ![Sonra](hidden-after.png) |

## Windows üzerinde tekrarlama

Depo kökünden PowerShell ile çalıştırın. `lamps` klasöründe aynı adlı deneme dosyaları varsa yeniden yazılır.

```powershell
cmake -S . -B build -DVG_BUILD_KIT_TOOLS=ON -DVG_BUILD_EDITOR=ON -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
New-Item -ItemType Directory -Path lamps -Force | Out-Null
build/Release/lamptest.exe 50 1 lamps
$files = @(0..16 | ForEach-Object { 'sablon_{0:d2}' -f $_ }) + @(1..6 | ForEach-Object { 'tohum_{0:d4}' -f $_ })
foreach ($name in $files) {
    build/Release/isect_kit.exe valtorre.vkit --lamps "lamps/$name.vfar"
    if ($LASTEXITCODE -ne 0) { throw $name }
}
$env:ISECT_DETAIL = '1'
0..8 | ForEach-Object { build/Release/isect_kit.exe valtorre.vkit $_ --visible }
build/Release/sweep.exe valtorre.vkit 2 2 1234 --csv sweep.csv
$env:FIT_LOD = '1'
$env:FIT_THREADS = '1'
build/Release/fittest.exe valtorre.vkit 0 --cars 1 --detail
build/Release/AracStudyosu.exe --size 1600 900 --tab 7 --far 6 --shot atolye.png
build/Release/AracStudyosu.exe --size 1280 720 --design 17 --far 6 --far-tak --lights --noui --yaw -0.3 --pitch 0.16 --dist 6.4 --shot takili-muscle.png
```
