/*
   MIT License

  Copyright (c) 2023 Felix Biego
  
  Dimodifikasi oleh bangdc90 untuk menghindari konflik dengan namespace Config dalam proyek

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  SOFTWARE.

  ______________  _____
  ___  __/___  /_ ___(_)_____ _______ _______
  __  /_  __  __ \__  / _  _ \__  __ `/_  __ \
  _  __/  _  /_/ /_  /  /  __/_  /_/ / / /_/ /
  /_/     /_.___/ /_/   \___/ _\__, /  \____/
							  /____/

*/

#include "ChronosESP32Patched.h"
#include "Config.h"

// Implementasi dasar metode-metode yang diperlukan

BLECharacteristic *ChronosESP32Patched::pCharacteristicTX = nullptr;
BLECharacteristic *ChronosESP32Patched::pCharacteristicRX = nullptr;

ChronosESP32Patched::ChronosESP32Patched() : ESP32Time(0) {
    _inited = false;
    _subscribed = false;
    _batteryLevel = 100;
    _isCharging = false;
    _connected = false;
    _batteryChanged = false;
    _hour24 = true;
    _cameraReady = false;
    _notificationIndex = 0;
    _weatherSize = 0;
    _weatherCity = "";
    _weatherTime = "";
    _appCode = 0;
    _appVersion = "";
    _touch.state = false;
    _touch.x = 0;
    _touch.y = 0;
    _sosContact = 0;
    _contactSize = 0;
    _screenConf = CF_ESP32_240x240;
    _infoTimer.time = 0;
    _infoTimer.active = false;
    _findTimer.time = 0;
    _findTimer.active = false;
    _incomingData.length = 0;
    _outgoingData.length = 0;
    _sendESP = false;
    _chunked = false;
}

ChronosESP32Patched::ChronosESP32Patched(String name, ChronosScreen screen) : ESP32Time(0) {
    _watchName = name;
    _screenConf = screen;
    _inited = false;
    _subscribed = false;
    _batteryLevel = 100;
    _isCharging = false;
    _connected = false;
    _batteryChanged = false;
    _hour24 = true;
    _cameraReady = false;
    _notificationIndex = 0;
    _weatherSize = 0;
    _weatherCity = "";
    _weatherTime = "";
    _appCode = 0;
    _appVersion = "";
    _touch.state = false;
    _touch.x = 0;
    _touch.y = 0;
    _sosContact = 0;
    _contactSize = 0;
    _infoTimer.time = 0;
    _infoTimer.active = false;
    _findTimer.time = 0;
    _findTimer.active = false;
    _incomingData.length = 0;
    _outgoingData.length = 0;
    _sendESP = false;
    _chunked = false;
}

void ChronosESP32Patched::begin() {
    if (_inited) {
        return;
    }
    
    // Menginisialisasi perangkat BLE
    // Mengonversi dari String ke std::string
    NimBLEDevice::init(std::string(_watchName.c_str()));
    
    // Membuat server
    NimBLEServer *pServer = NimBLEDevice::createServer();
    BLEDevice::setMTU(517);
    pServer->setCallbacks(this);
    
    // Membuat service
    NimBLEService *pService = pServer->createService(SERVICE_UUID);
    
    // Membuat characteristics
    pCharacteristicTX = pService->createCharacteristic(
                            CHARACTERISTIC_UUID_TX,
                            NIMBLE_PROPERTY::NOTIFY);
    
    pCharacteristicRX = pService->createCharacteristic(
                            CHARACTERISTIC_UUID_RX,
                            NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    
    pCharacteristicTX->setCallbacks(this);
    pCharacteristicRX->setCallbacks(this);
    
    // Memulai service
    pService->start();
    
    // Menginisialisasi advertising
    NimBLEAdvertising *pAdvertising = pServer->getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->enableScanResponse(true);
	pAdvertising->setPreferredParams(0x06, 0x12); // functions that help with iPhone connections issue
	pAdvertising->setName(_watchName.c_str());
	pAdvertising->start();

    
    _inited = true;
    _address = NimBLEDevice::getAddress().toString().c_str();
    
    Serial.println("ChronosESP32Patched started: " + _address);
}

bool ChronosESP32Patched::isRunning() {
    return _inited;
}

void ChronosESP32Patched::stop(bool clearAll) {
    if (!_inited) {
        return;
    }
    
    NimBLEDevice::deinit(clearAll);
    _inited = false;
    _subscribed = false;
    _connected = false;
}

void ChronosESP32Patched::setName(String name) {
    _watchName = name;
}

void ChronosESP32Patched::setScreen(ChronosScreen screen) {
    _screenConf = screen;
}

bool ChronosESP32Patched::isConnected() {
    return _connected;
}

void ChronosESP32Patched::setConnectionCallback(void (*callback)(bool)) {
    connectionChangeCallback = callback;
}

void ChronosESP32Patched::setNotificationCallback(void (*callback)(Notification)) {
    notificationReceivedCallback = callback;
}

void ChronosESP32Patched::setRingerCallback(void (*callback)(String, bool)) {
    ringerAlertCallback = callback;
}

void ChronosESP32Patched::setConfigurationCallback(void (*callback)(ConfigType, uint32_t, uint32_t)) {
    configurationReceivedCallback = callback;
}

void ChronosESP32Patched::setDataCallback(void (*callback)(uint8_t *, int)) {
    dataReceivedCallback = callback;
}

void ChronosESP32Patched::setRawDataCallback(void (*callback)(uint8_t *, int)) {
    rawDataReceivedCallback = callback;
}

void ChronosESP32Patched::setHealthRequestCallback(void (*callback)(HealthRequest, bool)) {
    healthRequestCallback = callback;
}

void ChronosESP32Patched::onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo) {
    _connected = true;
    
    if (connectionChangeCallback != nullptr) {
        connectionChangeCallback(_connected);
    }
}

void ChronosESP32Patched::onDisconnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo, int reason) {
	_connected = false;
	BLEDevice::startAdvertising();
	_touch.state = false; // release touch
	_musicInfo = MusicInfo(); // clear stale now-playing info
	_musicVersion++;

	if (_navigation.active)
	{
		_navigation.active = false;
		if (configurationReceivedCallback != nullptr)
		{
			configurationReceivedCallback(CF_NAV_DATA, _navigation.active ? 1 : 0, 0);
		}
	}

	if (connectionChangeCallback != nullptr)
	{
		connectionChangeCallback(false);
	}
    Serial.println("BLE disconnected, restarting advertising");
}

void ChronosESP32Patched::onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) {
    if (pCharacteristic->getUUID().toString() == CHARACTERISTIC_UUID_RX) {
        std::string pData = pCharacteristic->getValue();
        int len = pData.length();
        
        if (len > 0) {
#if MUSIC_DEBUG
            Serial.printf("[W] len=%d %02X %02X %02X %02X %02X %02X %02X\n", len,
                          (uint8_t)pData[0], (uint8_t)pData[1], (uint8_t)pData[2],
                          (uint8_t)pData[3], len > 4 ? (uint8_t)pData[4] : 0,
                          len > 5 ? (uint8_t)pData[5] : 0,
                          len > 6 ? (uint8_t)pData[6] : 0);
#endif
            if (rawDataReceivedCallback != nullptr) {
                rawDataReceivedCallback((uint8_t *)pData.data(), len);
            }

            if ((pData[0] == 0xAB || pData[0] == 0xEA) && (pData[3] == 0xFE || pData[3] == 0xFF)) {
                // AWAL paket baru: pData[1..2] = panjang payload (tidak termasuk 3 byte header).
                // length = total byte frame = payload + 3 header.
                _incomingData.length = pData[1] * 256 + pData[2] + 3;

                // Menyalin seluruh chunk input ke buffer.
                if (len > (int)sizeof(_incomingData.data)) {
                    len = sizeof(_incomingData.data); // mencegah overflow
                }
                for (int i = 0; i < len; i++) {
                    _incomingData.data[i] = pData[i];
                }
                _incomingReceived = len;

                if (_incomingReceived >= _incomingData.length) {
                    // Cukup dalam 1 frame.
                    dataReceived();
                } else {
#if MUSIC_DEBUG
                    Serial.printf("[PKT] start: declared=%d have=%d (split)\n",
                                  _incomingData.length, _incomingReceived);
#endif
                    // Paket musik (0x9D) dari aplikasi dikirim tanpa chunking dan
                    // dipotong diam-diam di MTU (20 byte) oleh Android; chunk
                    // lanjutan tak pernah datang. Parse bagian awal yang ada
                    // (state + warna ada di byte 6..12, judul/artis parsial)
                    // agar status pemutaran tetap terbaca.
                    if (_incomingReceived >= 7 &&
                        _incomingData.data[3] == 0xFE &&
                        _incomingData.data[4] == 0x9D) {
                        _incomingData.length = _incomingReceived;
                        dataReceived();
                    }
                }
            }
            else {
                // CHUNK BERIKUTNYA: menyambung langsung setelah byte yang telah diterima.
                // Membuang byte pertama (pData[0] = index chunk) jika MTU menyertakannya; konten
                // menyambung byte berikutnya yang perlu digabungkan.
                int payloadOffset = (len > 0 && _incomingReceived > 0) ? 1 : 0;
                int copyable = len - payloadOffset;
                if (copyable <= 0) {
                    return;
                }

                // Mencegah overflow buffer.
                if (_incomingReceived + copyable > (int)sizeof(_incomingData.data)) {
                    copyable = (int)sizeof(_incomingData.data) - _incomingReceived;
                }
                if (copyable <= 0) {
                    _incomingReceived = 0;
                    _incomingData.length = 0;
                    return;
                }

                for (int i = 0; i < copyable; i++) {
                    _incomingData.data[_incomingReceived + i] = pData[i + payloadOffset];
                }
                _incomingReceived += copyable;

                if (_incomingReceived >= _incomingData.length) {
                    dataReceived();
                }
#if MUSIC_DEBUG
                else {
                    Serial.printf("[PKT] chunk: declared=%d have=%d\n",
                                  _incomingData.length, _incomingReceived);
                }
#endif
            }
        }
    }
}

void ChronosESP32Patched::onSubscribe(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo, uint16_t subValue) {
    _subscribed = true;
    syncRequest();
}

bool ChronosESP32Patched::isSubscribed() {
    return _subscribed;
}

void ChronosESP32Patched::sendCommand(uint8_t *command, size_t length, bool force_chunked) {
    if (!_inited || !_subscribed) {
        return;
    }
    
    if (length > 0) {
        if (pCharacteristicTX != nullptr) {
            pCharacteristicTX->setValue(command, length);
            pCharacteristicTX->notify();
        }
    }
}

void ChronosESP32Patched::dataReceived() {
    // Menandai sudah selesai diproses agar chunk berikutnya memulai paket baru dengan bersih.
    _incomingReceived = 0;

    // Memeriksa apakah ada data
    if (_incomingData.length < 1) {
        return;
    }
    int len = _incomingData.length;
    
    #if BLE_RAW_DUMP
    // Log raw data received (for debugging) with special formatting
    Serial.print("Received data: ");
    for (int i = 0; i < len; i++) {
        Serial.printf("%02X ", _incomingData.data[i]);
    }
    Serial.println();
#endif
    
    // Mengirim ke callback jika pengguna ingin memproses data mentah
    if (rawDataReceivedCallback != nullptr) {
        rawDataReceivedCallback(_incomingData.data, _incomingData.length);
    }
    
    // Mengirim data ke callback umum jika terdaftar
    if (dataReceivedCallback != nullptr) {
        dataReceivedCallback(_incomingData.data, _incomingData.length);
    }
    
    // Memproses data sesuai format
    if (_incomingData.data[0] == 0xAB) {
        switch (_incomingData.data[4]) {
            // Menangani reset
            case 0x23:
                if (configurationReceivedCallback != nullptr) {
                    configurationReceivedCallback(ConfigType::CF_RST, 0, 0);
                }
                break;
                
            // Menangani permintaan pengukuran kesehatan
            case 0x31:
                switch (_incomingData.data[5]) {
                    case 0x0A:
                        if (healthRequestCallback != nullptr) {
                            healthRequestCallback(HealthRequest::HR_HEART_RATE_MEASURE, _incomingData.data[6]);
                        }
                        break;
                    case 0x12:
                        if (healthRequestCallback != nullptr) {
                            healthRequestCallback(HealthRequest::HR_BLOOD_OXYGEN_MEASURE, _incomingData.data[6]);
                        }
                        break;
                    case 0x22:
                        if (healthRequestCallback != nullptr) {
                            healthRequestCallback(HealthRequest::HR_BLOOD_PRESSURE_MEASURE, _incomingData.data[6]);
                        }
                        break;
                }
                break;
                
            // Menangani permintaan pengukuran semua indikator kesehatan
            case 0x32:
                if (healthRequestCallback != nullptr) {
                    healthRequestCallback(HealthRequest::HR_MEASURE_ALL, _incomingData.data[6]);
                }
                break;
                
            // Menangani permintaan data langkah kaki
            case 0x51:
                if (_incomingData.data[5] == 0x80) {
                    if (healthRequestCallback != nullptr) {
                        healthRequestCallback(HealthRequest::HR_STEPS_RECORDS, true);
                    }
                }
                break;
                
            // Menangani permintaan data tidur
            case 0x52:
                if (_incomingData.data[5] == 0x80) {
                    if (healthRequestCallback != nullptr) {
                        healthRequestCallback(HealthRequest::HR_SLEEP_RECORDS, true);
                    }
                }
                break;
                
            // Menangani pencarian perangkat
            case 0x71:
                if (configurationReceivedCallback != nullptr) {
                    configurationReceivedCallback(ConfigType::CF_FIND, 0, 0);
                }
                break;
                
            // Menangani notifikasi
            case 0x72: {
                int icon = _incomingData.data[6];
                int state = _incomingData.data[7];
                
                String message = "";
                for (int i = 8; i < _incomingData.length; i++) {
                    message += (char)_incomingData.data[i];
                }
                
                if (icon == 0x01) {
                    // Perintah dering bel
                    if (ringerAlertCallback != nullptr) {
                        ringerAlertCallback(message, true);
                    }
                    break;
                }
                if (icon == 0x02) {
                    // Perintah membatalkan dering bel
                    if (ringerAlertCallback != nullptr) {
                        ringerAlertCallback(message, false);
                    }
                    break;
                }
                if (state == 0x02) {
                    _notificationIndex++;
                    _notifications[_notificationIndex % NOTIF_SIZE].icon = icon;
                    _notifications[_notificationIndex % NOTIF_SIZE].app = "App"; // Bisa menggunakan appName(icon) jika diimplementasikan
                    _notifications[_notificationIndex % NOTIF_SIZE].time = "Now";
                    splitTitle(message, _notifications[_notificationIndex % NOTIF_SIZE].title, _notifications[_notificationIndex % NOTIF_SIZE].message, icon);
                    
                    if (notificationReceivedCallback != nullptr) {
                        notificationReceivedCallback(_notifications[_notificationIndex % NOTIF_SIZE]);
                    }
                }
                break;
            }
            
            // Pengaturan alarm
            case 0x73: {
                uint8_t hour = _incomingData.data[8];
                uint8_t minute = _incomingData.data[9];
                uint8_t repeat = _incomingData.data[10];
                bool enabled = _incomingData.data[7];
                uint32_t index = (uint32_t)_incomingData.data[6];
                
                if (index < ALARM_SIZE) {
                    _alarms[index].hour = hour;
                    _alarms[index].minute = minute;
                    _alarms[index].repeat = repeat;
                    _alarms[index].enabled = enabled;
                    
                    if (configurationReceivedCallback != nullptr) {
                        uint32_t alarm = ((uint32_t)hour << 24) | ((uint32_t)minute << 16) | ((uint32_t)repeat << 8) | ((uint32_t)enabled);
                        configurationReceivedCallback(ConfigType::CF_ALARM, index, alarm);
                    }
                }
                break;
            }
            
            // Pengaturan mode 24 jam
            case 0x7C:
                _hour24 = (_incomingData.data[6] == 0);
                if (configurationReceivedCallback != nullptr) {
                    configurationReceivedCallback(ConfigType::CF_HR24, 0, (uint32_t)(_incomingData.data[6] == 0));
                }
                break;

            // Data prakiraan cuaca harian (icon + suhu)
            case 0x7E: {
                _weatherTime = getTime("%H:%M");
                _weatherSize = 0;
                for (int k = 0; k < (len - 6) / 2; k++) {
                    if (k >= WEATHER_SIZE) {
                        break;
                    }
                    int icon = _incomingData.data[(k * 2) + 6] >> 4;
                    int sign = (_incomingData.data[(k * 2) + 6] & 1) ? -1 : 1;
                    int temp = ((int)_incomingData.data[(k * 2) + 7]) * sign;
                    int dy = getDayofWeek() + k;
                    _weather[k].day = dy % 7;
                    _weather[k].icon = icon;
                    _weather[k].temp = temp;
                    _weatherSize++;
                }
                Serial.printf("[WEATHER] forecast n=%d\n", _weatherSize);
                if (configurationReceivedCallback != nullptr) {
                    configurationReceivedCallback(ConfigType::CF_WEATHER, 1, 0);
                }
                break;
            }

            // Suhu tertinggi/terendah harian
            case 0x88: {
                for (int k = 0; k < (len - 6) / 2; k++) {
                    if (k >= WEATHER_SIZE) {
                        break;
                    }
                    int signH = ((_incomingData.data[(k * 2) + 6] >> 7) & 1) ? -1 : 1;
                    int tempH = ((int)_incomingData.data[(k * 2) + 6] & 0x7F) * signH;

                    int signL = ((_incomingData.data[(k * 2) + 7] >> 7) & 1) ? -1 : 1;
                    int tempL = ((int)_incomingData.data[(k * 2) + 7] & 0x7F) * signL;

                    _weather[k].high = tempH;
                    _weather[k].low = tempL;
                }
                Serial.println("[WEATHER] high/low");
                if (configurationReceivedCallback != nullptr) {
                    configurationReceivedCallback(ConfigType::CF_WEATHER, 2, 0);
                }
                break;
            }

            // UV index + tekanan udara
            case 0x8A: {
                _weather[0].uv = _incomingData.data[6];
                _weather[0].pressure =
                    (_incomingData.data[7] * 256) + _incomingData.data[8];
                Serial.println("[WEATHER] uv/pressure");
                break;
            }
                
            // Camera status
            case 0x79:
                _cameraReady = (_incomingData.data[6] == 1);
                if (configurationReceivedCallback != nullptr) {
                    configurationReceivedCallback(ConfigType::CF_CAMERA, 0, (uint32_t)_incomingData.data[6]);
                }
                break;
                
            // Info baterai ponsel
            case 0x91:
                if (_incomingData.data[3] == 0xFF || _incomingData.data[3] == 0xFE) {
                    _phoneCharging = _incomingData.data[6] == 1;
                    _phoneBatteryLevel = _incomingData.data[7];
                    
                    if (configurationReceivedCallback != nullptr) {
                        configurationReceivedCallback(ConfigType::CF_PBAT, _phoneCharging ? 1 : 0, _phoneBatteryLevel);
                    }
                }
                break;
                
            // Pembaruan waktu
            case 0x93:
                if (_incomingData.length >= 14) {
                    this->setTime(_incomingData.data[13], _incomingData.data[12], _incomingData.data[11], 
                                 _incomingData.data[10], _incomingData.data[9], 
                                 _incomingData.data[7] * 256 + _incomingData.data[8]);
                    
                    if (configurationReceivedCallback != nullptr) {
                        configurationReceivedCallback(ConfigType::CF_TIME, 0, 0);
                    }
                }
                break;

            // Info lagu yang sedang diputar (music info)
            case 0x9D:
                if (_incomingData.data[3] == 0xFE) {
                    switch (_incomingData.data[5]) {
                        case 0x80: {
                            // Status pemutaran + nama app + package
                            _musicInfo.state = _incomingData.data[6];
                            _musicInfo.backgroundColor = ((uint32_t)_incomingData.data[7] << 16) |
                                                         ((uint32_t)_incomingData.data[8] << 8) |
                                                         (uint32_t)_incomingData.data[9];
                            _musicInfo.textColor = ((uint32_t)_incomingData.data[10] << 16) |
                                                   ((uint32_t)_incomingData.data[11] << 8) |
                                                   (uint32_t)_incomingData.data[12];

                            int i = 13;
                            _musicInfo.appName = "";
                            while (i < len && _incomingData.data[i] != 0) {
                                _musicInfo.appName += (char)_incomingData.data[i];
                                i++;
                            }
                            i++;
                            _musicInfo.packageName = "";
                            while (i < len && _incomingData.data[i] != 0) {
                                _musicInfo.packageName += (char)_incomingData.data[i];
                                i++;
                            }

                            _musicVersion++;
#if MUSIC_DEBUG
                            Serial.printf("[MUSIC] rx app='%s' pkg='%s' state=%d\n",
                                          _musicInfo.appName.c_str(),
                                          _musicInfo.packageName.c_str(),
                                          (int)_musicInfo.state);
#endif
                            if (configurationReceivedCallback != nullptr) {
                                configurationReceivedCallback(ConfigType::CF_MUSIC, 0, _musicInfo.state);
                            }
                            break;
                        }
                        case 0x81: {
                            // Judul lagu
                            _musicInfo.title = "";
                            int i = 7;
                            while (i < len && _incomingData.data[i] != 0) {
                                _musicInfo.title += (char)_incomingData.data[i];
                                i++;
                            }
#if MUSIC_DEBUG
                            Serial.printf("[MUSIC] rx title='%s'\n", _musicInfo.title.c_str());
#endif
                            _musicVersion++;
                            if (configurationReceivedCallback != nullptr) {
                                configurationReceivedCallback(ConfigType::CF_MUSIC, 1, _musicInfo.state);
                            }
                            break;
                        }
                        case 0x82: {
                            // Nama penyanyi
                            _musicInfo.artist = "";
                            int i = 7;
                            while (i < len && _incomingData.data[i] != 0) {
                                _musicInfo.artist += (char)_incomingData.data[i];
                                i++;
                            }
#if MUSIC_DEBUG
                            Serial.printf("[MUSIC] rx artist='%s'\n", _musicInfo.artist.c_str());
#endif
                            _musicVersion++;
                            if (configurationReceivedCallback != nullptr) {
                                configurationReceivedCallback(ConfigType::CF_MUSIC, 2, _musicInfo.state);
                            }
                            break;
                        }
                        default:
                            break;
                    }
                }
                break;
                
            // Info aplikasi
            case 0xCA:
                if (_incomingData.data[3] == 0xFE) {
                    _appCode = (_incomingData.data[6] * 256) + _incomingData.data[7];
                    _appVersion = "";
                    for (int i = 8; i < _incomingData.length; i++) {
                        if (_incomingData.data[i] != 0) {
                            _appVersion += (char)_incomingData.data[i];
                        }
                    }
                    
                    if (configurationReceivedCallback != nullptr) {
                        configurationReceivedCallback(ConfigType::CF_APP, _appCode, 0);
                    }
                    
                    _sendESP = true;
                }
                break;
                
            // Navigation icon data
            case 0xEE:
                if (_incomingData.data[3] == 0xFE) {
                    // Navigation icon data received
                    uint8_t pos = _incomingData.data[6];
                    uint32_t crc = uint32_t(_incomingData.data[7] << 24) | uint32_t(_incomingData.data[8] << 16) | 
                                  uint32_t(_incomingData.data[9] << 8) | uint32_t(_incomingData.data[10]);
                    
                    if (pos < 3 && (_incomingData.length - 11) <= 96) { // Ensure pos is valid and data length is reasonable
                        if (crc != _navIconPendingCrc) {
                            _navIconPendingCrc = crc;
                            _navIconChunkMask = 0;
                        }

                        for (int i = 0; i < (_incomingData.length - 11); i++) {
                            if ((i + (96 * pos)) < ICON_DATA_SIZE) {
                                _navigation.icon[i + (96 * pos)] = _incomingData.data[11 + i];
                            }
                        }

                        const uint8_t newMask = _navIconChunkMask | (uint8_t)(1u << pos);
                        Serial.printf("Nav icon part %d received, CRC: 0x%08X\n", pos, crc);
                        if (_navIconChunkMask != 0x07 && newMask == 0x07) {
                            _navigation.hasIcon = true;
                            _navigation.iconCRC = crc;

                            if (configurationReceivedCallback != nullptr) {
                                configurationReceivedCallback(ConfigType::CF_NAV_ICON, pos, crc);
                            }
                            Serial.printf("Navigation icon complete, CRC: 0x%08X\n", crc);
                        }
                        _navIconChunkMask = newMask;
                    }
                }
                break;
                
            // Navigation data
            case 0xEF:
                if (_incomingData.data[3] == 0xFE) {
                    // Navigation data received
                    if (_incomingData.data[5] == 0x00) {
                        // Navigation inactive
                        _navigation.active = false;
                        _navigation.eta = "Navigation";
                        _navigation.title = "Chronos";
                        _navigation.duration = "Inactive";
                        _navigation.distance = "";
                        _navigation.speed = "";
                        _navigation.directions = "Start navigation on Google maps";
                        _navigation.hasIcon = false;
                        _navigation.isNavigation = false;
                        _navigation.iconCRC = 0xFFFFFFFF;
                        
                        Serial.println("Navigation is inactive");
                    }
                    else if (_incomingData.data[5] == 0xFF) {
                        // Navigation disabled
                        _navigation.active = false;
                        _navigation.title = "Chronos";
                        _navigation.duration = "Disabled";
                        _navigation.distance = "";
                        _navigation.speed = "";
                        _navigation.eta = "Navigation";
                        _navigation.directions = "Check Chronos app settings";
                        _navigation.hasIcon = false;
                        _navigation.isNavigation = false;
                        _navigation.iconCRC = 0xFFFFFFFF;
                        
                        Serial.println("Navigation is disabled");
                    }
                    else if (_incomingData.data[5] == 0x80) {
                        _navigation.active = true;
                        _navigation.hasIcon = _incomingData.data[6] == 1;
                        _navigation.isNavigation = _incomingData.data[7] == 1;
                        _navigation.iconCRC = uint32_t(_incomingData.data[8] << 24) | uint32_t(_incomingData.data[9] << 16) | uint32_t(_incomingData.data[10] << 8) | uint32_t(_incomingData.data[11]);

                        int i = 12;
                        
                        // Title (urutan field sesuai library asli)
                        _navigation.title = "";
                        while (i < _incomingData.length && _incomingData.data[i] != 0)
                        {
                            _navigation.title += char(_incomingData.data[i]);
                            i++;
                        }
                        i++;

                        // Duration 
                        _navigation.duration = "";
                        while (i < _incomingData.length && _incomingData.data[i] != 0)
                        {
                            _navigation.duration += char(_incomingData.data[i]);
                            i++;
                        }
                        i++;

                        // Distance
                        _navigation.distance = "";
                        while (i < _incomingData.length && _incomingData.data[i] != 0)
                        {
                            _navigation.distance += char(_incomingData.data[i]);
                            i++;
                        }
                        i++;

                        // ETA
                        _navigation.eta = "";
                        while (i < _incomingData.length && _incomingData.data[i] != 0)
                        {
                            _navigation.eta += char(_incomingData.data[i]);
                            i++;
                        }
                        i++;

                        // Directions
                        _navigation.directions = "";
                        while (i < _incomingData.length && _incomingData.data[i] != 0)
                        {
                            _navigation.directions += char(_incomingData.data[i]);
                            i++;
                        }
                        i++;

                        // Speed
                        _navigation.speed = "";
                        while (i < _incomingData.length && _incomingData.data[i] != 0)
                        {
                            _navigation.speed += char(_incomingData.data[i]);
                            i++;
                        }
                        
                        Serial.println("Navigation data received - Raw fields:");
                        Serial.println("Title: [" + _navigation.title + "]");
                        Serial.println("Duration: [" + _navigation.duration + "]");
                        Serial.println("Distance: [" + _navigation.distance + "]");
                        Serial.println("ETA: [" + _navigation.eta + "]");
                        Serial.println("Directions: [" + _navigation.directions + "]");
                        Serial.println("Speed: [" + _navigation.speed + "]");
                        
                        printNavigationDetails();
                    }
                    
                    if (configurationReceivedCallback != nullptr) {
                        configurationReceivedCallback(ConfigType::CF_NAV_DATA, _navigation.active ? 1 : 0, 0);
                    }
                }
                break;
                
            // Default - menangani perintah lain jika perlu
            default:
                break;
        }
    }
    else if (_incomingData.data[0] == 0xEA) {
        if (_incomingData.data[4] == 0x7E) {
            switch (_incomingData.data[5]) {
                case 0x01: {
                    // Weather city
                    String city = "";
                    for (int c = 7; c < _incomingData.length; c++) {
                        city += (char)_incomingData.data[c];
                    }
                    _weatherCity = city;
                    Serial.printf("[WEATHER] city=%s\n", city.c_str());
                    
                    if (configurationReceivedCallback != nullptr) {
                        configurationReceivedCallback(ConfigType::CF_WEATHER, 0, 1);
                    }
                    break;
                }
                case 0x02: {
                    // Hourly forecast
                    int size = _incomingData.data[6];
                    int hour = _incomingData.data[7];
                    
                    for (int z = 0; z < size; z++) {
                        if (hour + z >= FORECAST_SIZE) {
                            break;
                        }
                        
                        // Parse forecast data
                        // (Implementation depends on your forecast structure)
                    }
                    break;
                }
                default:
                    Serial.printf("[WEATHER] subcmd=0x%02X\n", _incomingData.data[5]);
                    break;
            }
        }
    }
    
    // Reset buffer after processing
    _incomingData.length = 0;
}

// Fungsi bantuan untuk memisahkan judul dan isi notifikasi
void ChronosESP32Patched::splitTitle(const String &input, String &title, String &message, int icon) {
    int pos = input.indexOf('\n');
    if (pos > 0) {
        title = input.substring(0, pos);
        message = input.substring(pos + 1);
    } else {
        title = input;
        message = "";
    }
}

// Metode bantuan untuk mendekode UTF-8 - Disederhanakan
String ChronosESP32Patched::decodeUTF8(const uint8_t* data, int length) {
    if (length <= 0 || data == nullptr) {
        return "";
    }
    
    // String Arduino ESP32 sudah mendukung UTF-8, cukup konversi dari uint8_t* ke char*
    String result;
    result.reserve(length);
    
    for (int i = 0; i < length && data[i] != 0; i++) {
        result += (char)data[i];
    }
    
    return result;
}

void ChronosESP32Patched::sendInfo() {
    if (!_connected || !_subscribed) {
        return;
    }
    
    // Info dasar tentang ESP32 sesuai format aplikasi Chronos
    uint8_t infoCmd[] = {0xAB, 0x00, 0x11, 0xFF, 0x92, 0xC0, 
                         CHRONOSESP_VERSION_MAJOR, 
                         (CHRONOSESP_VERSION_MINOR * 10 + CHRONOSESP_VERSION_PATCH),
                         0x00, 0xFB, 0x1E, 0x40, 0xC0, 0x0E, 0x32, 0x28, 0x00, 0xE2, 
                         (uint8_t)_screenConf, 0x80};
    
    sendCommand(infoCmd, 20);
    Serial.println("Sent device info to Chronos app");
}

void ChronosESP32Patched::loop() {
    if (!_inited) {
        return;
    }
    
    unsigned long now = millis();
    
    // Menangani timer dan tugas berkala
    
    // Mengirim info baterai jika telah berubah
    if (_batteryChanged && _connected && _subscribed) {
        sendBattery();
    }
    
    // Mengirim info ESP secara berkala (setiap 60 detik)
    static unsigned long lastInfoTime = 0;
    if (_connected && _subscribed && now - lastInfoTime > 60000) {
        lastInfoTime = now;
        sendInfo();
    }
    
    // Menangani timer pencarian ponsel
    if (_findTimer.active && now - _findTimer.time > _findTimer.duration) {
        _findTimer.active = false;
        findPhone(false); // Otomatis mematikan pencarian setelah waktu yang ditentukan
    }
}

Navigation ChronosESP32Patched::getNavigation() {
    // Print navigation details with our specific format
    printNavigationDetails();
    
    return _navigation;
}

MusicInfo &ChronosESP32Patched::getMusicInfo() {
    return _musicInfo;
}

int ChronosESP32Patched::getWeatherCount() {
    return _weatherSize;
}

String ChronosESP32Patched::getWeatherCity() {
    return _weatherCity;
}

String ChronosESP32Patched::getWeatherTime() {
    return _weatherTime;
}

Weather ChronosESP32Patched::getWeatherAt(int index) {
    return _weather[index % WEATHER_SIZE];
}

bool ChronosESP32Patched::capturePhoto() {
    if (!_connected || !_subscribed) {
        return false;
    }
    
    uint8_t command[] = {0x9B, 0x00};
    sendCommand(command, sizeof(command));
    return true;
}

void ChronosESP32Patched::syncRequest() {
    uint8_t syncCmd[] = {0xAB, 0x00, 0x03, 0xFE, 0x23, 0x80};
    sendCommand(syncCmd, sizeof(syncCmd));
}

void ChronosESP32Patched::findPhone(bool state) {
    if (!_connected || !_subscribed) {
        return;
    }
    
    // Menggunakan struktur perintah yang tepat dari library asli
    uint8_t c = state ? 0x01 : 0x00;
    uint8_t findCmd[] = {0xAB, 0x00, 0x04, 0xFF, 0x7D, 0x80, c};
    sendCommand(findCmd, 7);
    
    // Mengatur timer jika sedang mencari
    if (state) {
        _findTimer.time = millis();
        _findTimer.active = true;
        _findTimer.duration = 30000; // 30 detik seperti pada library asli
    } else {
        _findTimer.active = false;
    }
}

void ChronosESP32Patched::printNavigationDetails() {
    Serial.println("\n===== NAVIGATION DATA DETAILS =====");
    Serial.printf("Active: %s\n", _navigation.active ? "true" : "false");
    Serial.printf("Is Navigation: %s\n", _navigation.isNavigation ? "true" : "false");
    Serial.printf("Has Icon: %s\n", _navigation.hasIcon ? "true" : "false");
    
    // Menampilkan field data sesuai urutan yang benar (library asli)
    Serial.printf("Title: %s\n", _navigation.title.c_str());
    Serial.printf("Duration: %s\n", _navigation.duration.c_str());
    Serial.printf("Distance: %s\n", _navigation.distance.c_str());
    Serial.printf("ETA: %s\n", _navigation.eta.c_str());
    Serial.printf("Directions: %s\n", _navigation.directions.c_str());
    Serial.printf("Speed: %s\n", _navigation.speed.c_str());
    Serial.printf("Icon CRC: 0x%08X\n", _navigation.iconCRC);
    Serial.println("==================================");
}

void ChronosESP32Patched::setBattery(uint8_t level, bool charging) {
    _batteryLevel = level;
    _isCharging = charging;
    _batteryChanged = true;
    
    // Jika sudah terhubung, segera kirim info baterai
    if (_connected && _subscribed) {
        sendBattery();
    }
}

void ChronosESP32Patched::sendBattery() {
    if (!_connected || !_subscribed) {
        return;
    }
    
    // Menggunakan struktur perintah yang tepat seperti pada library ChronosESP32 asli
    uint8_t c = _isCharging ? 0x01 : 0x00;
    uint8_t batCmd[] = {0xAB, 0x00, 0x05, 0xFF, 0x91, 0x80, c, _batteryLevel};
    sendCommand(batCmd, 8);
    _batteryChanged = false;
}
