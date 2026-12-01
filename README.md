# Vigenère Şifreleme ve Kırma Aracı

Saf C99 ile yazılmış, komut satırından çalışan bir **Vigenère şifreleme / çözme**
aracı. Anahtarı bilinmeyen şifreli metinleri de **Index of Coincidence (IoC)**
ve **ki-kare (χ²) frekans analizi** ile otomatik olarak kırar.

- Yalnızca standart C kütüphanesi kullanır, harici bağımlılık yoktur.
- `gcc -std=c99 -Wall -Wextra -pedantic` ile **sıfır uyarı** verir.
- Dosya boyutu sınırı yoktur: girdi, gerektikçe büyüyen dinamik bellekle okunur.
- Linux, macOS ve Windows'ta (MinGW) derlenir.

## İçindekiler

- [Derleme](#derleme)
- [Kullanım](#kullanım)
- [Şifreleme kuralları](#şifreleme-kuralları)
- [Kırma algoritması nasıl çalışır?](#kırma-algoritması-nasıl-çalışır)
- [Testler](#testler)
- [Çıkış kodları](#çıkış-kodları)
- [Proje yapısı](#proje-yapısı)

## Derleme

Gerekenler: `gcc` ve GNU `make`.

```sh
# Linux / macOS
make            # programı derler -> ./vigenere
make test       # birim testlerini çalıştırır
make clean      # derleme çıktılarını siler
```

```powershell
# Windows (MinGW / MSYS2)
mingw32-make
mingw32-make test
mingw32-make clean
```

Makefile, Windows'ta hem `cmd.exe` hem de `sh` kabuğuyla çalışacak şekilde
yazılmıştır. Farklı bir derleyici için: `make CC=clang`.

> **Windows notu:** Türkçe mesajlar UTF-8 olarak yazılır. Konsolda bozuk
> karakter görürseniz önce `chcp 65001` çalıştırın.

## Kullanım

```
vigenere encrypt -k ANAHTAR [-i girdi.txt] [-o cikti.txt]
vigenere decrypt -k ANAHTAR [-i girdi.txt] [-o cikti.txt]
vigenere crack [-i sifreli.txt] [-o cozulmus.txt] [--max-len 20] [--top 3]
vigenere --help
```

`-i` verilmezse metin **stdin**'den okunur, `-o` verilmezse **stdout**'a yazılır.
Bu sayede araç boru (pipe) ile zincirlenebilir.

### encrypt — şifreleme

```console
$ cat mesaj.txt
Attack at dawn! Meet me near the old bridge at 6 o'clock.

$ vigenere encrypt -k LEMON -i mesaj.txt
Lxfopv ef rnhr! Ysre qq brlv fvr zpp pethss ne 6 s'ozbno.
```

Büyük/küçük harf korunur; boşluk, noktalama ve rakamlar aynen kalır.

### decrypt — çözme

```console
$ vigenere encrypt -k LEMON -i mesaj.txt -o mesaj.enc
$ vigenere decrypt -k lemon -i mesaj.enc
Attack at dawn! Meet me near the old bridge at 6 o'clock.
```

Anahtar büyük/küçük harf duyarsızdır: `LEMON`, `lemon` ve `LeMoN` aynıdır.
Boru ile de kullanılabilir:

```console
$ echo "Hello, World!" | vigenere encrypt -k Lemon | vigenere decrypt -k LEMON
Hello, World!
```

### crack — anahtarı bilmeden kırma

[`examples/`](examples/) klasöründeki şifreli metin (anahtar: `LANTERN`)
üzerinde gerçek çıktı:

```console
$ vigenere crack -i examples/ciphertext.txt -o cozulmus.txt --max-len 15 --top 5
Analiz edilen harf sayısı: 1872

IoC tablosu (İngilizce ~0.066, rastgele ~0.038):
  Uzunluk  Ort. IoC
        1  0.0441  ######################
        2  0.0441  ######################
        3  0.0438  ######################
        4  0.0439  ######################
        5  0.0440  ######################
        6  0.0442  ######################
        7  0.0700  ###################################  <- seçilen
        8  0.0440  ######################
        9  0.0444  ######################
       10  0.0442  ######################
       11  0.0445  ######################
       12  0.0442  ######################
       13  0.0442  ######################
       14  0.0700  ###################################
       15  0.0435  ######################

En olası 5 anahtar uzunluğu (IoC'ye göre):
  1. uzunluk 14  IoC = 0.0700
  2. uzunluk  7  IoC = 0.0700
  3. uzunluk 11  IoC = 0.0445
  4. uzunluk  9  IoC = 0.0444
  5. uzunluk  6  IoC = 0.0442
  (Not: gerçek uzunluğun katları da yüksek IoC verir; eşiği geçen EN KÜÇÜK uzunluk seçilir.)

Bulunan anahtar uzunluğu: 7
Bulunan anahtar: LANTERN

Çözülmüş metnin ilk 300 karakteri:
----------------------------------------
The Lighthouse Keeper's Notebook

For eleven years Tomas kept the light on the northern cape, and for eleven
years he wrote a few lines in the same green notebook every evening. Most
entries were short: the direction of the wind, the height of the waves, the
name of a ship that passed close to the r...
----------------------------------------
```

Dikkat edin: 14 uzunluğunun IoC'si 7'den biraz daha yüksek çıktı, ama 14
gerçek uzunluğun (7) bir katı olduğu için program doğru olarak **7**'yi seçti.

- Metnin tamamı `-o` ile verilen dosyaya (ya da stdout'a) yazılır.
- **Rapor nereye yazılır?** `-o` verilmişse stdout'a; verilmemişse, stdout'taki
  çözülmüş metinle karışmasın diye stderr'e. Böylece
  `vigenere crack < sifreli.txt > cozulmus.txt` komutu temiz bir dosya üretir.
- Metin 200 harften kısaysa sonucun güvenilir olmayabileceği uyarısı verilir.

### --help

```console
$ vigenere --help
Kullanım:
  vigenere encrypt -k ANAHTAR [-i girdi.txt] [-o cikti.txt]
  vigenere decrypt -k ANAHTAR [-i girdi.txt] [-o cikti.txt]
  vigenere crack [-i sifreli.txt] [-o cozulmus.txt] [--max-len N] [--top N]
  vigenere --help

Seçenekler:
  -k, --key ANAHTAR  Yalnızca A-Z harflerinden oluşan anahtar (büyük/küçük harf fark etmez)
  -i, --input DOSYA  Girdi dosyası (verilmezse stdin)
  -o, --output DOSYA Çıktı dosyası (verilmezse stdout)
  --max-len N        crack: denenecek en büyük anahtar uzunluğu (varsayılan 20, en fazla 100)
  --top N            crack: gösterilecek en olası uzunluk sayısı (varsayılan 3)
  -h, --help         Bu yardımı gösterir

Yalnızca A-Z / a-z harfleri şifrelenir; diğer karakterler aynen kalır.
crack raporu, -o verilmişse stdout'a, verilmemişse stderr'e yazılır
(böylece stdout'taki çözülmüş metinle karışmaz).
```

### Hata örnekleri

```console
$ vigenere encrypt -k AB1C -i mesaj.txt
vigenere: hata: anahtar yalnızca A-Z harflerinden oluşmalı: 3. karakter A-Z harfi değil

$ vigenere decrypt -k KEY -i yok.txt
vigenere: hata: 'yok.txt' açılamadı: No such file or directory

$ vigenere crack --max-len 0
vigenere: hata: --max-len için 1 ile 100 arasında bir tam sayı girin: 0
Yardım için: vigenere --help
```

## Şifreleme kuralları

- Yalnızca İngiliz alfabesindeki **A-Z / a-z** harfleri şifrelenir.
- Büyük/küçük harf korunur (`LEMON` anahtarıyla `Hello` → `Sixzb`).
- Harf olmayan karakterler (boşluk, noktalama, rakam, satır sonu, `ç ş ğ ü ö ı İ`
  gibi Türkçe harfler) **aynen kalır** ve anahtarı **ilerletmez**.
- Anahtar boş olamaz ve yalnızca harflerden oluşmalıdır; aksi hâlde program
  hatalı karakterin konumunu belirterek hata verir.

Matematiksel olarak, harfleri `A=0, B=1, …, Z=25` diye numaralarsak:

```
şifreleme:  C_i = (P_i + K_(i mod m)) mod 26
çözme:      P_i = (C_i - K_(i mod m)) mod 26
```

Burada `P` düz metin harfi, `C` şifreli harf, `K` anahtar harfi, `m` anahtar
uzunluğu ve `i` harfin (yalnızca harfler sayılarak) sırasıdır.

## Kırma algoritması nasıl çalışır?

Temel gözlem: anahtar uzunluğu `m` ise metindeki 1., (m+1)., (2m+1). … harflerin
hepsi **aynı** anahtar harfiyle kaydırılmıştır. Bu harfleri bir **sütunda**
toplarsak, o sütun basit bir **Sezar şifresi** olur. Sezar şifresi harf
frekanslarını değiştirmez, yalnızca kaydırır. Kırma iki adımda yapılır.

### Adım 0 — Hazırlık

Metinden yalnızca harfler alınır ve 0-25 arası sayılara çevrilir. Boşluk ve
noktalama anahtarı ilerletmediği için analizde de yok sayılır.

### Adım 1 — Anahtar uzunluğunu bulmak (Index of Coincidence)

**Index of Coincidence (IoC)**, metinden rastgele seçilen iki harfin aynı harf
olma olasılığıdır:

```
          Σ  n_i · (n_i − 1)
IoC  =  ─────────────────────        (i = A … Z)
             N · (N − 1)
```

- `n_i`: `i` harfinin metinde kaç kez geçtiği, `N`: toplam harf sayısı.
- Pay, aynı harften oluşan çiftlerin sayısı; payda, tüm olası çiftlerin sayısıdır.

| Metin türü             | Beklenen IoC |
|------------------------|--------------|
| İngilizce düz metin    | ≈ 0.066      |
| Rastgele harfler       | ≈ 0.038 (1/26) |

İngilizcede bazı harfler (E, T, A…) çok sık geçtiği için IoC yüksektir. Sezar
kaydırması harflerin adını değiştirir ama sayımlarını değiştirmez; bu yüzden
**doğru** uzunluğa göre ayrılmış her sütunun IoC'si ≈ 0.066 olur. Yanlış
uzunlukta sütunlarda farklı kaydırmalar karışır, dağılım düzleşir ve IoC
0.038'e yaklaşır.

Algoritma:

1. `1`'den `--max-len`'e kadar her `m` için harfleri `m` sütuna böl.
2. Her sütunun IoC'sini hesapla ve ortalamasını al.
3. **Katlar tuzağı:** Gerçek uzunluk 7 ise 14, 21 … de yüksek IoC verir; çünkü
   14 sütuna bölünce her sütun yine tek bir anahtar harfiyle şifrelenmiştir.
   Bu yüzden "en yüksek IoC" değil, eşiği geçen **en küçük** uzunluk seçilir:

   ```
   eşik = 0.038 + 0.75 · (0.066 − 0.038) ≈ 0.059
   ```

4. Hiçbir uzunluk eşiği geçemezse (ör. çok kısa metin), en yüksek IoC'nin
   %90'ına ulaşan **en küçük** uzunluk seçilir.

Kısa metinlerde büyük uzunluklar anlamsızdır (2 harflik bir sütunun IoC'si ya
0 ya 1'dir). Bu yüzden her sütuna en az 5 harf düşecek şekilde üst sınır
otomatik olarak küçültülür ve bu durum raporda belirtilir.

### Adım 2 — Her anahtar harfini bulmak (ki-kare testi)

Her sütun için 26 olası kaydırmanın hepsi denenir. Sütun `s` kadar geri
kaydırılarak çözülür ve ortaya çıkan harf dağılımının İngilizceye ne kadar
benzediği **ki-kare (χ²)** istatistiğiyle ölçülür:

```
           (G_i − B_i)²
χ²(s) = Σ  ────────────        (i = A … Z)
               B_i
```

- `G_i`: `s` kaydırmasıyla çözülmüş sütunda `i` harfinin **gözlenen** sayısı
- `B_i = N · f_i`: **beklenen** sayı (`N` sütundaki harf sayısı, `f_i` İngilizcede
  `i` harfinin frekansı; örneğin `f_E ≈ 0.127`)

χ² ne kadar küçükse dağılım İngilizceye o kadar yakındır. En küçük χ²'yi veren
`s` kaydırması, o sütunun anahtar harfidir (`s = 0 → A`, `s = 1 → B`, …).

### Adım 3 — Çözme

Bulunan anahtarla metin normal şekilde çözülür; rapor ve çözülmüş metin yazılır.

### Sınırlamalar

- Yöntem metnin **İngilizce** olduğunu varsayar (frekans tablosu İngilizcedir).
- Kısa metinlerde (≈ 200 harften az) istatistik zayıflar, sonuç yanlış olabilir.
- Kendini tekrar eden anahtarlarda (`ABAB`) en kısa eşdeğer anahtar (`AB`)
  bulunur; bu, metni aynı şekilde çözer.

## Testler

```console
$ make test
Vigenère birim testleri
=======================
[GEÇTİ] bilinen örnek: ATTACK AT DAWN + LEMON = LXFOPV EF RNHR
[GEÇTİ] küçük harf korunur ve küçük harfli anahtar aynı sonucu verir
[GEÇTİ] şifrele + çöz = orijinal (büyük/küçük harf, noktalama, UTF-8)
...
[GEÇTİ] crack 3 harflik anahtarı bulur (SUN)
[GEÇTİ] crack 5 harflik anahtarı bulur (BREAD)
[GEÇTİ] crack 8 harflik anahtarı bulur (VILLAGER)
[GEÇTİ] crack 12 harflik anahtarı bulur (CRYPTOGRAPHY)
...
-----------------------
Toplam: 28, geçen: 28, kalan: 0
SONUÇ: GEÇTİ
```

Testler şunları kapsar: şifrele+çöz döngüsünün orijinali geri vermesi, harf dışı
karakterlerin anahtarı ilerletmemesi, geçersiz anahtarların reddi, IoC
formülü, 3/5/8/12 harflik anahtarların kırılması, `--top` sıralaması ve kenar
durumlar (boş metin, harfsiz metin, çok kısa metin).

## Çıkış kodları

| Kod | Anlamı                                   |
|-----|------------------------------------------|
| 0   | Başarılı                                 |
| 2   | Eksik / hatalı argüman                   |
| 3   | Dosya okunamadı ya da yazılamadı         |
| 4   | Geçersiz anahtar                         |
| 5   | Bellek yetersiz                          |
| 6   | Metin kırılamadı (ör. hiç harf yok)      |

## Proje yapısı

```
.
├── Makefile              # make / make test / make clean
├── README.md
├── src/
│   ├── main.c            # komut satırı argümanları, komutlar, crack raporu
│   ├── vigenere.c/.h     # şifreleme, çözme, anahtar doğrulama
│   ├── cracker.c/.h      # IoC ile uzunluk, ki-kare ile anahtar bulma
│   └── io.c/.h           # dinamik bellekle dosya/stdin okuma, dosya/stdout yazma
├── tests/
│   └── test.c            # birim testleri (GEÇTİ / KALDI)
└── examples/
    ├── plaintext.txt     # özgün İngilizce metin (~2400 karakter)
    ├── ciphertext.txt    # LANTERN anahtarıyla şifrelenmiş hâli
    └── key.txt           # kullanılan anahtar
```

### Tasarım notları

- **Modüler yapı:** Şifreleme ve kırma mantığı G/Ç'den bağımsızdır; bellekteki
  bir tampon üzerinde çalışır. Bu sayede testler dosya kullanmadan yazılabilir.
- **Bellek güvenliği:** Her `malloc`/`realloc` dönüşü kontrol edilir; tampon
  büyütülürken taşma (`SIZE_MAX`) kontrolü yapılır. Her ayırma noktası yapay
  olarak başarısız kılınarak hata yollarında sızıntı olmadığı doğrulanmıştır.
- **Locale bağımsızlık:** `isalpha`/`toupper` yerine açık ASCII aralık kontrolü
  kullanılır; böylece Türkçe gibi locale'lerde `ı`/`İ` sorunları yaşanmaz ve
  UTF-8 baytları bozulmadan geçer.
- **Satır sonları:** Dosyalar metin kipinde açılır. Windows'ta okurken `\r\n`
  `\n`'e, yazarken `\n` `\r\n`'e çevrilir; böylece dosya ve stdin/stdout aynı
  şekilde davranır. Linux/macOS'ta dosyalar bayt bayt aynen korunur.
