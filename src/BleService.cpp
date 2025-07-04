#include "BleService.h"

// Static pointer to access the service instance from callbacks
BleService *BleService::instance = nullptr;

BleService::BleService(ComputeTask &computeTask)
    : computeTask(computeTask), pServer(nullptr), pService(nullptr),
      pVitalsChar(nullptr), pDeviceInfoChar(nullptr), pStatusChar(nullptr),
      taskHandle(nullptr), isRunning(false), isConnected(false),
      status("disconnected")
{
    instance = this; // Set static instance
}

bool BleService::begin()
{
    Serial.println("BleService: Initializing BLE device...");

    // Initialize BLE device
    BLEDevice::init(BLE_DEVICE_NAME);
    Serial.print("BleService: Device name set to '");
    Serial.print(BLE_DEVICE_NAME);
    Serial.println("'");

    pServer = BLEDevice::createServer();
    if (!pServer)
    {
        Serial.println("BleService: ERROR - Failed to create BLE server");
        return false;
    }

    pServer->setCallbacks(new ServerCallbacks());
    Serial.println("BleService: BLE server created with callbacks");

    // Create BLE service
    pService = pServer->createService(BLE_SERVICE_UUID);
    if (!pService)
    {
        Serial.println("BleService: ERROR - Failed to create BLE service");
        return false;
    }
    Serial.print("BleService: Service created with UUID: ");
    Serial.println(BLE_SERVICE_UUID);

    // Create characteristics
    pVitalsChar = pService->createCharacteristic(
        BLE_VITALS_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    if (!pVitalsChar)
    {
        Serial.println("BleService: ERROR - Failed to create vitals characteristic");
        return false;
    }
    Serial.println("BleService: Vitals characteristic created");

    pDeviceInfoChar = pService->createCharacteristic(
        BLE_DEVICE_INFO_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ);
    if (!pDeviceInfoChar)
    {
        Serial.println("BleService: ERROR - Failed to create device info characteristic");
        return false;
    }
    Serial.println("BleService: Device info characteristic created");

    pStatusChar = pService->createCharacteristic(
        BLE_STATUS_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    if (!pStatusChar)
    {
        Serial.println("BleService: ERROR - Failed to create status characteristic");
        return false;
    }
    Serial.println("BleService: Status characteristic created");

    // Start service
    pService->start();
    Serial.println("BleService: Service started");

    // Start advertising
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06); // General discoverable mode
    pAdvertising->start();
    Serial.println("BleService: Advertising started - device is discoverable");

    // Configure battery voltage pin
    pinMode(BATTERY_VOLTAGE_PIN, INPUT);
    analogReadResolution(12);
    analogSetPinAttenuation(BATTERY_VOLTAGE_PIN, ADC_11db);
    Serial.println("BleService: Battery monitoring configured");

    status = "ready";
    Serial.println("BleService: Initialization complete - status: ready");
    return true;
}

void BleService::start()
{
    if (!isRunning)
    {
        isRunning = true;
        Serial.println("BleService: Starting BLE service task");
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
    Serial.print("BleService: Task running with ");
    Serial.print(BLE_STATUS_UPDATE_INTERVAL);
    Serial.println("ms update interval");

    uint32_t updateCounter = 0;

    while (isRunning)
    {
        updateCounter++;

        if (isConnected)
        {
            Serial.print("BleService: Update #");
            Serial.print(updateCounter);
            Serial.println(" - Connected client detected");

            updateVitals();
            updateStatus();
            updateDeviceInfo();
        }
        else
        {
            if (updateCounter % 10 == 0) // Print every 10th update when not connected
            {
                Serial.print("BleService: Update #");
                Serial.print(updateCounter);
                Serial.println(" - No client connected, advertising...");
            }
        }

        vTaskDelay(BLE_STATUS_UPDATE_INTERVAL / portTICK_PERIOD_MS);
    }
}

void BleService::updateVitals()
{
    // Get vitals JSON from ComputeTask
    String vitalsJson = computeTask.getVitalsJson();

    if (vitalsJson.length() > 0)
    {
        pVitalsChar->setValue(vitalsJson.c_str());
        pVitalsChar->notify();

        Serial.print("BleService: Vitals updated and notified - ");
        Serial.print(vitalsJson.length());
        Serial.println(" bytes");
        Serial.print("BleService: Vitals data: ");
        Serial.println(vitalsJson);
    }
    else
    {
        Serial.println("BleService: WARNING - Empty vitals data");
    }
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

    Serial.print("BleService: Device info updated - ");
    Serial.println(deviceInfoJson);
}

void BleService::updateStatus()
{
    // Create status JSON
    JsonDocument doc;
    doc["status"] = status;
    doc["isConnected"] = isConnected;
    doc["uptime"] = millis();
    doc["freeHeap"] = ESP.getFreeHeap();

    String statusJson;
    serializeJson(doc, statusJson);
    pStatusChar->setValue(statusJson.c_str());
    pStatusChar->notify();

    Serial.print("BleService: Status updated and notified - ");
    Serial.println(statusJson);
}

float BleService::readBatteryLevel()
{
    // Read battery voltage (mV)
    uint16_t raw = analogRead(BATTERY_VOLTAGE_PIN);
    float voltage = (raw * ADC_VREF) / (float)ADC_RESOLUTION;
    // Scale up due to voltage divider (2:1 ratio)
    voltage *= 2.0;

    // Convert to percentage (linear approximation)
    float percentage = ((voltage - BATTERY_VOLTAGE_MIN) / (BATTERY_VOLTAGE_MAX - BATTERY_VOLTAGE_MIN)) * 100.0;
    if (percentage < 0.0)
        percentage = 0.0;
    if (percentage > 100.0)
        percentage = 100.0;

    // Detailed battery logging
    Serial.print("BleService: Battery - Raw ADC=");
    Serial.print(raw);
    Serial.print(", Voltage=");
    Serial.print(voltage, 0);
    Serial.print("mV, Level=");
    Serial.print(percentage, 1);
    Serial.println("%");

    // Battery level warnings
    if (percentage < 20.0)
    {
        Serial.println("BleService: WARNING - Low battery level!");
    }
    else if (percentage < 10.0)
    {
        Serial.println("BleService: CRITICAL - Very low battery level!");
    }

    return percentage;
}

void BleService::ServerCallbacks::onConnect(BLEServer *pServer)
{
    if (BleService::instance)
    {
        BleService::instance->isConnected = true;
        BleService::instance->status = "connected";
        Serial.println("BleService: *** CLIENT CONNECTED ***");
        Serial.print("BleService: Connected clients: ");
        Serial.println(pServer->getConnectedCount());
    }
}

void BleService::ServerCallbacks::onDisconnect(BLEServer *pServer)
{
    if (BleService::instance)
    {
        BleService::instance->isConnected = false;
        BleService::instance->status = "disconnected";
        Serial.println("BleService: *** CLIENT DISCONNECTED ***");
        Serial.print("BleService: Remaining clients: ");
        Serial.println(pServer->getConnectedCount());
    }

    // Restart advertising
    BLEDevice::startAdvertising();
    Serial.println("BleService: Advertising restarted after disconnection");
}
