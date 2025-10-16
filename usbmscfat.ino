// esp32_ffat_msc.ino
#include "USB.h"
#include "USBMSC.h"
#include "FFat.h"
#include "USBCDC.h"

USBCDC USBSerial;
USBMSC MSC;

const esp_partition_t* fat_partition = nullptr;
#define BLOCK_SIZE 512
// Callbacks para USB MSC
static int32_t msc_read(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize) {
   /* size_t addr = fat_partition->address + (lba * 512) + offset;
    esp_partition_read(fat_partition, addr - fat_partition->address, (uint32_t*)buffer, bufsize);*/
    esp_partition_read(fat_partition, offset + (lba * BLOCK_SIZE), (uint32_t*)buffer, bufsize);
    return bufsize;
}

static int32_t msc_write(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize) {
   /* size_t addr = fat_partition->address + (lba * 512) + offset;
    // Borrar sector si es necesario (FFat ya maneja esto, pero para raw write lo hacemos)
    esp_partition_erase_range(fat_partition, (addr - fat_partition->address) & ~(4095), 4096);
    esp_partition_write(fat_partition, addr - fat_partition->address, (uint32_t*)buffer, bufsize);*/
    esp_partition_erase_range(fat_partition, offset + (lba * BLOCK_SIZE), bufsize);

  // Write data to flash memory in blocks from buffer
  esp_partition_write(fat_partition, offset + (lba * BLOCK_SIZE), (uint32_t*)buffer, bufsize);
    return bufsize;
}

static bool msc_start_stop(uint8_t power_condition, bool start, bool load_eject) {
    return true;
}

void listFATFiles(const char* dirname, uint8_t levels = 0) {
    File root = FFat.open(dirname);
    if (!root) {
        USBSerial.println("❌ Failed to open directory");
        return;
    }
    if (!root.isDirectory()) {
        USBSerial.println("❌ Not a directory");
        return;
    }

    USBSerial.printf("📁 Listing: %s\n", dirname);
    File file = root.openNextFile();
    while (file) {
        if (file.isDirectory()) {
            USBSerial.printf("  📂 DIR : %s\n", file.name());
            if (levels > 0) {
                listFATFiles(file.name(), levels - 1);
            }
        } else {
            USBSerial.printf("  📄 FILE: %s (%u bytes)\n", file.name(), file.size());
        }
        file = root.openNextFile();
    }
    root.close();
}

void setup() {
    USBSerial.begin();
    USB.begin();
    while (!USBSerial); // Espera a que se conecte el CDC (solo en modo USB-CDC)

    USBSerial.println("\n🚀 Iniciando sistema FAT32 con USB MSC...");

    // Buscar partición FAT
    fat_partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_DATA_FAT,
        "ffat"  // debe coincidir con el nombre en partitions.csv
    );

    if (!fat_partition) {
        USBSerial.println("❌ No se encontró partición FAT 'ffat'");
        return;
    }

    USBSerial.printf("✅ Partición FAT encontrada: %u bytes\n", fat_partition->size);

    // Montar FFat
    if (!FFat.begin()) {
        USBSerial.println("⚠️ FFat no montó. ¿Está formateada en FAT32?");
        // Opcional: formatear (¡borra todo!)
        // if (FFat.format()) {
        //     USBSerial.println("✅ Formateado FAT32");
        // } else {
        //     USBSerial.println("❌ Falló el formateo");
        //     return;
        // }
    } else {
        USBSerial.println("✅ FFat montado correctamente");
    }

 
    // Listar contenido
    listFATFiles("/");
 
    // Configurar USB MSC
    MSC.vendorID("ESP32-S2");
    MSC.productID("FAT32_MSC");
    MSC.productRevision("1.0");
    MSC.onRead(msc_read);
    MSC.onWrite(msc_write);
    MSC.onStartStop(msc_start_stop);
    MSC.mediaPresent(true);
    MSC.isWritable(true);
    MSC.begin(fat_partition->size / BLOCK_SIZE, BLOCK_SIZE); // FFat usa sectores de 512 bytes

    USB.begin(); // Activa USB (MSC + CDC)
    USBSerial.println("🔌 USB MSC listo. Conecta a tu PC.");
}

void loop() {
    delay(5000);
    // Opcional: volver a listar cada 5 segundos
    // listFATFiles("/");
}
