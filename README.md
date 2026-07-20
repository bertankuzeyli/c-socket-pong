# Pong (İstemci-Sunucu, C / Linux)

C dilinde POSIX soketleri ile yazılmış, terminalde çalışan iki oyunculu Pong.
Sunucu oyun mantığını (top fiziği, çarpışma, skor) yönetir ve her karede tam
oyun durumunu istemciye gönderir; iki taraf da oyunu görür.

## Derleme

```bash
cd sunucu && gcc sunucu.c -o sunucu
cd ../istemci && gcc client.c -o istemci
```

CMake ile:

```bash
cd sunucu && cmake -B build && cmake --build build
cd ../istemci && cmake -B build && cmake --build build
```

## Çalıştırma

İki ayrı terminalde (önce sunucu):

```bash
./sunucu/sunucu     # 1. terminal
./istemci/istemci   # 2. terminal
```

## Kontroller

- Sunucu tarafı = **sol** raket: `W` / `S`
- İstemci tarafı = **sağ** raket: `W` / `S`
- Çıkış: `q`

## Teknik notlar

- Otorite sunucudadır; istemci sadece tuş yollar ve gelen durumu çizer.
- Durum her karede sabit boyutlu bir yapı olarak gönderilir, istemci
  `recv(..., MSG_WAITALL)` ile tamamını okur (TCP framing sorununu çözer).
- Klavye `termios` ham modu, çizim ANSI kaçış dizileri ile yapılır.
# c-socket-pong
