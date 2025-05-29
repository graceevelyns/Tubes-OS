[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/RYoGTaJ4)
# TUGAS BESAR SISTEM OPERASI - IF2130 
> Milestone 0x00: Toolchain, Kernel, GDT

> Milestone 0x01: Interrupt, Driver

> Milestone 0x10: File System: EXT2

> Milestone 0x11: Paging, User Mode, Shell

> Milestone 0x100: Process, Scheduler, Multitasking

<img src="image.png" alt="alt text" height="400">

## Daftar Isi
* [Deskripsi Singkat](#deskripsi-singkat)
* [Requirements](#requirements)
* [Cara Menjalankan Program](#cara-menjalankan-program)
* [Anggota Kelompok](#anggota-kelompok)
* [Catatan untuk Developer](#catatan-untuk-developer)

## Deskripsi Singkat 
Dalam tugas besar ini, dibuat sebuah program sistem operasi pada arsitektur x86 32 bit dan dijalankan dalam pada emulator QEMU.

### Milestone 0x00: Toolchain, Kernel, GDT
![](milestone0x00.png)

### Milestone 0x01: Interrupt, Driver
#### Iterasi pertama
VGA mode 3h (80x25 text mode) - [Tag v0.1.2](https://github.com/labsister22/os-2025-keoshanyalahmitos/tree/v0.1.2)

![](milestone0x01-iterasi1.gif)

#### Iterasi kedua
VGA mode 13h (320x200 256 color) - [Tag v0.1.3](https://github.com/labsister22/os-2025-keoshanyalahmitos/tree/v0.1.3)

![](milestone0x01-iterasi2.gif)

### Milestone 0x10: File System: EXT2
File system EXT2 [Tag v0.2.1](https://github.com/labsister22/os-2025-keoshanyalahmitos/tree/v0.2.1)

![](milestone0x10.png)

### Milestone 0x11: Paging, User Mode, Shell
#### Iterasi pertama
Paging, User Mode, Shell - [Tag v0.3.1](https://github.com/labsister22/os-2025-keoshanyalahmitos/tree/v0.3.1)

#### Iterasi kedua
Paging, User Mode, Shell - [Tag v1.4.1](https://github.com/labsister22/os-2025-keoshanyalahmitos/tree/v1.4.1)

![](milestone0x11.gif)

### Milestone 0x100: Process, Scheduler, Multitasking
Paging, User Mode, Shell - [Tag v1.4.1](https://github.com/labsister22/os-2025-keoshanyalahmitos/tree/v1.4.1)

![](milestone0x11.gif)
 
 ## Requirements
 1. [Netwide Assembler](https://www.nasm.us/)
 2. [GNU C Compiler](org/linux/man-pages/man1/gcc.1.html)
 3. [GNU Linker](https://linux.die.net/man/1/ld)
 4. [QEMU - System i386](https://www.qemu.org/docs/master/system/target-i386.html)
 5. [GNU Make](https://www.gnu.org/software/make/)
 6. [genisoimage](https://linux.die.net/man/1/genisoimage)
 7. [GDB](https://man7.org/linux/man-pages/man1/gdb.1.html)
 8. [Sistem Operasi Ubuntu 22.04](https://releases.ubuntu.com/jammy/)
 9. [Visual Studio Code](https://code.visualstudio.com/)
 
 ## Cara Menjalankan Program
 1. Clone repository Github 
 ```bash
git clone https://github.com/labsister22/os-2025-keoshanyalahmitos.git
 ```
 2. Install semua [requirements](#requirements) yang dibutuhkan untuk program ini
 3. Jalankan program dengan memasukkan perintah berikut di terminal pada root workspace directory:
 ```bash
 make clean
 make all
 ```
4. Jika semua proses build berhasil, Anda dapat menjalankan program untuk kembali ke sesi terakhir dengan perintah:
 ```bash
 make run
 ```
 
 ## Anggota Kelompok
<table>
    <tr>
        <td colspan="3", align = "center"><center>Kelompok: keOShanyalahmitOS</center></td>
    </tr>
    <tr>
        <td>No.</td>
        <td>Nama</td>
        <td>NIM</td>
    </tr>
    <tr>
        <td>1.</td>
        <td>Nayla Zahira</td>
        <td>13523079</td>
    </tr>
    <tr>
        <td>2.</td>
        <td>Grace Evelyn Simon</td>
        <td>13523087</td>
    </tr>
    <tr>
        <td>3.</td>
        <td>Ahmad Ibrahim</td>
        <td>13523089</td>
    </tr>
        <tr>
        <td>4.</td>
        <td>Karol Yangqian Poetracahya</td>
        <td>13523093</td>
    </tr>
</table>

## Catatan untuk Developer
Saat ingin melakukan pengujian, pastikan untuk clean terlebih dahulu dengan perintah:
```bash
make clean
```
Kemudian, untuk melakukan build, gunakan perintah:
```bash
make build
```
Setelah itu, untuk menjalankan program, gunakan perintah:
```bash
make run
```
Catatan: `make run` akan melakukan build terlebih dahulu sebelum menjalankan program.

---