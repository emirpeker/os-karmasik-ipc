# Karmaşık IPC Mekanizması

İşletim Sistemleri dersi için üç süreç arasında mesaj ileten bir C uygulaması geliştireceğiz. Başlangıç programı ortak derleme ortamını ve bayt sınırını doğrular.

`Ana süreç → pipe → İşçi A → shared memory → İşçi B → Unix domain socket → Ana süreç`

Paylaşılan bellek alanına erişim, süreçler arası iki POSIX semaforuyla düzenlenecek. Pipe ve socket çerçevelerinde veri uzunluğu ağ bayt sırasında 4 bayt olarak taşınacak. Çerçeve başlık dahil en fazla 1.000 bayt, veri en fazla 996 bayt olacak. Uygulama uzunluğu UTF-8 baytları üzerinden kontrol edecek.

## Ortamı hazırla

Ekip için referans ortam Ubuntu 24.04 LTS. macOS’te bir Ubuntu sanal makinesi, Windows’ta WSL 2 üzerinde Ubuntu kullanabilirsiniz.

```sh
sudo apt update
sudo apt install -y build-essential git
uname -s
gcc --version
make --version
```

`uname -s` çıktısı `Linux` olmalı. Ortak depoyu klonladıktan sonra deponun kökünde aşağıdaki komutları çalıştırın.

```sh
git rev-parse --short HEAD
make
./build/ipc-demo
```

Beklenen başlangıç çıktısı aşağıdaki gibidir.

```text
IPC başlangıç programı hazır. Çerçeve 1000 bayt, veri en çok 996 bayt.
```

`make clean` derlenen başlangıç programını kaldırır. Çıktı, IPC kanallarının geliştirilmesinden önce kullanılan derleme kontrolüdür.

## İlk geliştirme turu

1. Emir, Talha ve Erdem aynı commit’i Linux ortamında derleyip çalıştırır.
2. Herkes commit kimliğini ve gördüğü çıktıyı Trello’daki ortak Linux ortamı kartına ekler.
3. Ortamlar doğrulanınca üç kişiye birer geliştirme kartı açılır. Her kartta beklenen çıktı ve test ölçütü yazılır.
4. Bir başkası her kartın çıktısını kontrol eder. Üçü de tamamlandığında sonraki tur açılır.

Proje PDF’si ve akış görseli [OS Trello panosunda](https://trello.com/b/jKmoDGeo/os) yer alır.
