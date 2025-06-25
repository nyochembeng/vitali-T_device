#ifndef BLE_SERVICE_H
#define BLE_SERVICE_H

#include <BLEDevice.h>
#include <BLEServer.h>
#include <ArduinoJson.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "tasks/ComputeTask.h"
#include "config/Config.h"
#include "board/PinMap.h"

class BleService
{
public:
    BleService(ComputeTask &computeTask);
    bool begin();        // Initialize BLE server
    void start();        // Start the FreeRTOS task
    void updateVitals(); // Update vitals characteristic
    void updateStatus(); // Update status characteristic

    // Static instance for callback access
    static BleService *instance;

private:
    static void taskWrapper(void *param); // FreeRTOS task entry point
    void run();                           // Main task loop
    void updateDeviceInfo();              // Update device info characteristic
    float readBatteryLevel();             // Read battery level (%)

    class ServerCallbacks : public BLEServerCallbacks
    {
        void onConnect(BLEServer *pServer) override;
        void onDisconnect(BLEServer *pServer) override;
    };

    ComputeTask &computeTask;           // Reference to ComputeTask
    BLEServer *pServer;                 // BLE server
    BLEService *pService;               // BLE service
    BLECharacteristic *pVitalsChar;     // Vitals characteristic
    BLECharacteristic *pDeviceInfoChar; // Device info characteristic
    BLECharacteristic *pStatusChar;     // Status characteristic
    TaskHandle_t taskHandle;            // FreeRTOS task handle
    bool isRunning;                     // Task running status
    bool isConnected;                   // BLE connection status
    String status;                      // Device status (ready, connecting, connected, disconnected)
    int rssi;                           // RSSI (dBm)
};

#endif // BLE_SERVICE_H
