# Karmaşık IPC Mekanizması
## 1. Amaç ve sistem mimarisi

Bu projenin amacı, Linux üzerinde üç ayrı sürecin bir mesajı nasıl aktardığını ve ortak belleğe erişimi nasıl düzenlediğini göstermektir. C dilinde geliştirilen uygulamada ana süreç kullanıcı girdisini alır. İşçi A mesajı paylaşılan belleğe aktarır. İşçi B mesajı okur ve aldığı verinin uzunluğunu ana sürece bildirir. Ana süreç yanıtı almadan yeni bir istek göndermez. Soketten okuma için üç saniyelik zaman aşımı uygulanır.

```mermaid
flowchart LR
    P["Ana süreç"] -->|"Pipe · istek"| A["İşçi A"]
    A -->|"Paylaşılan bellek · tek mesaj"| B["İşçi B"]
    B -->|"Unix soketi · alındı yanıtı"| P
```

**Pipe** ana süreçten İşçi A’ya tek yönlü veri aktarır. İşçi A önce uzunluk başlığını okur, ardından bu başlığın belirttiği sayıda veri baytını alır. **Paylaşılan bellek** iki işçinin aynı mesaj alanına erişmesini sağlar. İşçi A bu alana yazar, İşçi B ise veriyi kendi tamponuna kopyalar. **Unix alan soketi** aynı makinedeki İşçi B ile ana süreç arasında yanıt kanalı sağlar. Örneğin `Merhaba` isteğinde İşçi B’nin oluşturduğu yanıt `ALINDI 7 bayt` olur.

## 2. Mesaj biçimi ve boyut sınırı

Her çerçevenin ilk **4 baytı**, veri uzunluğunu ağ bayt sırasındaki 32 bit işaretsiz bir tam sayı olarak taşır. Gönderen uzunluğu `htonl` ile kodlar, alıcı `ntohl` ile çözer. Pipe ve akış tipi soket üzerinde tek okuma tüm çerçeveyi getirmeyebilir. Bu nedenle alıcı, başlığı ve veriyi ayrı ayrı tamamlar.

Çerçeve en fazla **1.000 bayt** olduğundan veri alanına **996 bayt** sığar. 997 bayt veri, başlıkla birlikte 1.001 bayt tuttuğu için reddedilir. Satır sonu ve C dizgesinin sonundaki sıfır baytı mesaja eklenmez. UTF-8’de bir `ş` iki bayt yer kaplar. Bu yüzden 498 adet `ş` tam sınıra ulaşır, 499 adet ise sınırı aşar.

## 3. Paylaşılan bellek ve senkronizasyon

Ana süreç `shm_open` ile bellek nesnesini oluşturur, `ftruncate` ile boyutunu ayarlar ve `mmap` çağrısında `MAP_SHARED` kullanır. İki işçi `fork()` ile bu eşlemeyi devralır. Mesaj alanının yanında tutulan iki POSIX semaforu, süreçler arasında kullanılmak üzere `pshared=1` ile başlatılır. Semaforların bellekte kapladığı yer çerçeve sınırına dahil edilmez.

| Semafor | İlk değer | İşlev |
| --- | ---: | --- |
| `empty` | 1 | Başlangıçta alan boştur ve İşçi A yazabilir. |
| `ready` | 0 | İlk mesaj hazır olana kadar İşçi B bekler. |

1. İşçi A, `sem_wait(empty)` ile boş alanı alır ve başlıkla veriyi yazar.
2. Yazma tamamlanınca `sem_post(ready)` ile İşçi B’ye haber verir.
3. İşçi B, `sem_wait(ready)` sonrasında uzunluğu kontrol eder ve mesajı yerel tamponuna kopyalar.
4. Kopyalama bitince `sem_post(empty)` ile alanı yeniden yazmaya açar.

İşçi B alanı kopyalamadan serbest bıraksaydı İşçi A ilk mesajın üzerine yazabilirdi. Tur 1’deki bağımsız demoda İşçi B okumaya bir saniye geç başladı. İşçi A ikinci mesaj için bekledi ve İşçi B sırasıyla `abc` ve `XYZ` verilerini eksiksiz aldı.

## 4. Normal kapanış

Girdi bittiğinde ana süreç pipe’ın yazma ucunu kapatır. İşçi A, çerçeve sınırında dosya sonunu (EOF) algılayınca paylaşılan belleğe sıfır uzunluklu kapanış işareti yazar. Boş kullanıcı mesajı kabul edilmez. İşçi B işareti aldığında soket ucunu kapatır. Ana süreç soketten sıfır bayt okuyarak kapanışı doğrular. İşçiler kendi eşlemelerini kaldırır. Ana süreç `waitpid` ile iki işçinin de sonlanmasını bekler. Ardından `sem_destroy` ile semaforları yok eder, `munmap` ile eşlemeyi kaldırır ve `shm_unlink` ile nesnenin adını siler.

## 5. Birleşik test sonuçları

Kaynak sürümü `efeb063`, ortam Ubuntu 24.04 (WSL 2). Depo kökünde `make clean && make` ve ardından `make test` çalıştırıldı. Aşağıdaki kayıtlar birleşik testin aynı çalıştırmasına aittir.

| Girdi | Gözlenen sonuç |
| --- | --- |
| `Merhaba` | Ana süreç 993, İşçi A 994, İşçi B 995. Yanıt `ALINDI 7 bayt`. |
| 996 adet `a` | `ALINDI 996 bayt` |
| 997 adet `a` | `997 bayt reddedildi` |
| `son` | Ret sonrasında `ALINDI 3 bayt` |
| EOF | İki işçi kapandı, semaforlar ve paylaşılan bellek temizlendi. |

Ek satır testinde 498 adet `ş` kabul edildi, 499 adet reddedildi. Boş satır, 9.000 baytlık satır, CRLF, üç farklı PID ve sonu satır ayırıcı içermeyen girdi kontrolleri de geçti.
