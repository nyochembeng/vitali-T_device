#include "BleService.h"

// Static pointer to access the service instance from callbacks
BleService *BleService::instance = nullptr;

BleService::BleService(ComputeTask &computeTask)
    : computeTask(computeTask), pServer(nullptr), pService(nullptr),
      pVitalsChar(nullptr), pDeviceInfoChar(nullptr), pStatusChar(nullptr),
      taskHandle(nullptr), isRunning(false), isConnected(false),
      status("disconnected"), rssi(0)
{
    instance = this; // Set static instance
}

bool BleService::begin()
{
    // Initialize BLE device
    BLEDevice::init(BLE_DEVICE_NAME);
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());

    // Create BLE service
    pService = pServer->createService(BLE_SERVICE_UUID);

    // Create characteristics
    pVitalsChar = pService->createCharacteristic(
        BLE_VITALS_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    pDeviceInfoChar = pService->createCharacteristic(
        BLE_DEVICE_INFO_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ);
    pStatusChar = pService->createCharacteristic(
        BLE_STATUS_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);

    // Start service
    pService->start();

    // Start advertising
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06); // General discoverable mode
    pAdvertising->start();

    // Configure battery voltage pin
    pinMode(BATTERY_VOLTAGE_PIN, INPUT);
    analogReadResolution(12);
    analogSetPinAttenuation(BATTERY_VOLTAGE_PIN, ADC_11db);

    return true;
}

void BleService::start()
{
    if (!isRunning)
    {
        isRunning = true;
        xTaskCreatePinnedToCore(
            taskWrapper, "BleServiceTask", 4096, this, 2, &taskHandle, 1);
    }
}

void BleService::taskWrapper(void *param)
{
    BleService *service = static_cast<BleService *>(param);
    service->run();
}

void BleService::run()
{
    while (isRunning)
    {
        if (isConnected)
        {
            updateVitals();
            updateStatus();
            updateDeviceInfo();
        }
        vTaskDelay(BLE_STATUS_UPDATE_INTERVAL / portTICK_PERIOD_MS);
    }
}

void BleService::updateVitals()
{
    // Get vitals JSON from ComputeTask
    String vitalsJson = computeTask.getVitalsJson();
    pVitalsChar->setValue(vitalsJson.c_str());
    pVitalsChar->notify();
}

void BleService::updateDeviceInfo()
{
    // Create device info JSON
    JsonDocument doc;
    doc["deviceId"] = DEVICE_ID;
    doc["model"] = DEVICE_MODEL;
    doc["firmwareVersion"] = FIRMWARE_VERSION;
    doc["batteryLevel"] = readBatteryLevel();

    String deviceInfoJson;
    serializeJson(doc, deviceInfoJson);
    pDeviceInfoChar->setValue(deviceInfoJson.c_str());
}

void BleService::updateStatus()
{
    // Create status JSON
    JsonDocument doc;
    doc["status"] = status;
    doc["isConnected"] = isConnected;

    // Fix: Don't assign nullptr to int, omit the field or use -1
    if (isConnected)
    {
        doc["rssi"] = rssi;
    }
    else
    {
        doc["rssi"] = -999; // Use sentinel value instead of nullptr
    }

    String statusJson;
    serializeJson(doc, statusJson);
    pStatusChar->setValue(statusJson.c_str());
    pStatusChar->notify();
}

float BleService::readBatteryLevel()
{
    // Read battery voltage (mV)
    uint16_t raw = analogRead(BATTERY_VOLTAGE_PIN);
    float voltage = (raw * ADC_VREF) / (float)(ADC_RESOLUTION - 1);
    // Scale up due to voltage divider (2:1 ratio)
    voltage *= 2.0;

    // Convert to percentage (linear approximation)
    float percentage = ((voltage - BATTERY_VOLTAGE_MIN) / (BATTERY_VOLTAGE_MAX - BATTERY_VOLTAGE_MIN)) * 100.0;
    if (percentage < 0.0)
        percentage = 0.0;
    if (percentage > 100.0)
        percentage = 100.0;
    return percentage;
}

void BleService::ServerCallbacks::onConnect(BLEServer *pServer)
{
    if (BleService::instance)
    {
        BleService::instance->isConnected = true;
        BleService::instance->status = "connected";
        // Note: RSSI needs to be read from the client connection, not server
        // You might need to implement this differently based on your BLE library
        BleService::instance->rssi = -50; // Placeholder value
    }
}

void BleService::ServerCallbacks::onDisconnect(BLEServer *pServer)
{
    if (BleService::instance)
    {
        BleService::instance->isConnected = false;
        BleService::instance->status = "disconnected";
        BleService::instance->rssi = 0;
    }
    BLEDevice::startAdvertising(); // Restart advertising
}
