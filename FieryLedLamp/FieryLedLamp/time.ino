#ifdef USE_NTP

#define RESOLVE_INTERVAL      (INTERNET_CHECK_PERIOD * 1000UL)            // интервал проверки подключения к интеренету в миллисекундах (INTERNET_CHECK_PERIOD секунд)
                                                                          // при старте ESP пытается получить точное время от сервера времени в интрнете
                                                                          // эта попытка длится RESOLVE_TIMEOUT
                                                                          // если при этом отсутствует подключение к интернету (но есть WiFi подключение),
                                                                          // модуль будет подвисать на RESOLVE_TIMEOUT каждое срабатывание таймера, т.е., 1.5 секунды
                                                                          // чтобы избежать этого, будем пытаться узнать состояние подключения 1 раз в RESOLVE_INTERVAL 
                                                                          // попытки будут продолжаться до первой успешной синхронизации времени
                                                                          // до этого момента функции будильника работать не будут (или их можно ввести через USE_MANUAL_TIME_SETTING)
                                                                          // интервал последующих синхронизаций времени определяён в NTP_INTERVAL (30-60 минут)
                                                                          // при ошибках повторной синхронизации времени функции будильника отключаться не будут
#define RESOLVE_TIMEOUT       (1500UL)                                    // таймаут ожидания подключения к интернету в миллисекундах (1,5 секунды)
IPAddress ntpServerIp = {0, 0, 0, 0};

#endif

#if defined(USE_NTP) || defined(USE_MANUAL_TIME_SETTING) || defined(GET_TIME_FROM_PHONE)

/* оптимизируем структуру данных и их обработчик
static CHSV dawnColor = CHSV(0, 0, 0);                                    // цвет "рассвета"
static CHSV dawnColorMinus1 = CHSV(0, 0, 0);                              // для большей плавности назначаем каждый новый цвет только 1/10 всех диодов; каждая следующая 1/10 часть будет "оставать" на 1 шаг
static CHSV dawnColorMinus2 = CHSV(0, 0, 0);
static CHSV dawnColorMinus3 = CHSV(0, 0, 0);
static CHSV dawnColorMinus4 = CHSV(0, 0, 0);
static CHSV dawnColorMinus5 = CHSV(0, 0, 0);
static CHSV dawnColor = CHSV(0, 0, 0);*/
static CRGB dawnColor[6];
static CRGB sunsetColor[6];

static uint8_t dawnCounter = 0;                                           // счётчик первых 10 шагов будильника
static uint8_t sunsetCounter = 0;                                           // счётчик первых 10 шагов заката
static int8_t lastScheduleDay = -1;

void timeTick()
{
Save_File_Changes();
  
  #if USE_RTC
  if (rtc_on && hasRtc && !timeSynched) {
    RtcDateTime now = Rtc.GetDateTime();
    if (!wasError("setup IsDateTimeValid")) {
      LOG.print(F("Time synced from RTC: "));
      printDateTime(now);
      timeSynched = true;
    }
  }
#endif

if (timeTimer.isReady())
    {
      #ifdef USE_NTP
  if (espMode == 1U) {      
      if (!timeSynched)
      {
        if ((millis() - lastResolveTryMoment >= RESOLVE_INTERVAL || lastResolveTryMoment == 0) && connect)
        {
          resolveNtpServerAddress(ntpServerAddressResolved);              // пытаемся получить IP адрес сервера времени (тест интернет подключения) до тех пор, пока время не будет успешно синхронизировано
          lastResolveTryMoment = millis();
        }
        if (!ntpServerAddressResolved)
        {
         #if !USE_RTC
            return;                                                         // если нет интернет подключения, отключаем будильник до тех пор, пока оно не будет восстановлено
          #endif
        }
      }

#ifdef PHONE_N_MANUAL_TIME_PRIORITY
if (stillUseNTP)
#endif      
// если прошло более NTP_INTERVAL, значит, можно попытаться получить время с сервера точного времени один разок
      if (timeClient.update()){
         #ifdef WARNING_IF_NO_TIME
           noTimeClear();
         #endif
         timeSynched = true;
         #if defined(USE_MANUAL_TIME_SETTING) || defined(GET_TIME_FROM_PHONE) // если ручное время тоже поддерживается, сохраняем туда реальное на случай отвалившегося NTP
           manualTimeShift = localTimeZone.toLocal(timeClient.getEpochTime()) - millis() / 1000UL;
         #endif
          #if USE_RTC
          if (rtc_on && hasRtc) {
           timeToSet.InitWithEpoch32Time(timeClient.getEpochTime());
           Rtc.SetDateTime(timeToSet);
           LOG.println(F("Время синхронизировано с NTP"));
           }
         #endif
         #if defined(PHONE_N_MANUAL_TIME_PRIORITY) && !USE_RTC
           stillUseNTP = false;
         #endif
         getBrightnessForPrintTime();
      }
} //if (espMode == 1U)
      #endif //USE_NTP
      
      if (!timeSynched)                                                   // если время не было синхронизиировано ни разу, отключаем будильник до тех пор, пока оно не будет синхронизировано
      {
#if USE_TM1637
        if (tm1637_on && !DisplayFlag) display.displayByte(_dash, _dash, _dash, _dash);                  // отображаем прочерки
#endif
        return;
      }

      time_t currentLocalTime = getCurrentLocalTime();
      uint8_t thisDay = dayOfWeek(currentLocalTime);
      if (thisDay == 1) {
      thisDay = 6;
      } else {
      thisDay -= 2;
      }
      thisTime = hour(currentLocalTime) * 60 + minute(currentLocalTime);
      uint32_t thisFullTime = hour(currentLocalTime) * 3600 + minute(currentLocalTime) * 60 + second(currentLocalTime);
      if (lastScheduleDay != (int8_t)thisDay)
      {
        lastScheduleDay = thisDay;
        manualOff = false;
        dawnFlag = 0;
        dawnCounter = 0;
        for (uint8_t j = 0U; j < 6U; j++) {
        dawnColor[j] = 0;
        }
        manualsOff = false;
        sunsetFlag = 0;
        sunsetCounter = 0;
        for (uint8_t j = 0U; j < 6U; j++) {
        sunsetColor[j] = 0;
        }
      }
      printTime(thisTime, false, ONflag);   // проверка текущего времени и его вывод (если заказан и если текущее время соответстует заказанному расписанию вывода)
      printWeather(thisTime, false, ONflag); // периодический вывод погоды бегущей строкой
      if (last_minute != minute(currentLocalTime)
          #if USE_TM1637
            && (!tm1637_on || !DisplayFlag)
          #endif
          ) {
        hours = hour(currentLocalTime);                   // получаем значение часов
        last_minute = minute(currentLocalTime);           // получаем значение минут
        #if USE_TM1637
        if (tm1637_on) clockTicker_blink();
        #endif
        if (last_minute == 1) getBrightnessForPrintTime();
        
    #if USE_MP3_PLAYER
      if (alarm_advert_sound_on && mp3_player_connect == 4 && dawnFlag == 1 && dawnPosition >= 245) {
        //Serial.println ("Alarm");
        first_entry = 1;
        advert_hour = true;
        delay(mp3_delay);
        play_time_ADVERT();
        while (advert_flag) {
           play_time_ADVERT();
           HTTP.handleClient();
           #if USE_BUTTON
             buttonTick();
           #endif
           esp_task_wdt_reset();
           delay(1);
        }
        first_entry = 0;
        advert_hour = false;
      }
    #endif  // USE_MP3_PLAYER

    #if USE_MP3_PLAYER && USE_WEATHER
      if (alarm_weather_advert_sound_on && mp3_player_connect == 4 && dawnFlag == 1 && dawnPosition >= 245 && currentTemp > -999.0f) {
        int8_t t = (int8_t)constrain((int)round(currentTemp), -45, 45);
        start_weather_temp_ADVERT(t, alarm_weather_desc_advert_sound_on);
        while (weather_advert_flag) {
           play_weather_temp_ADVERT();
           HTTP.handleClient();
           #if USE_BUTTON
             buttonTick();
           #endif
           esp_task_wdt_reset();
           delay(1);
        }
      }
    #endif  // USE_MP3_PLAYER && USE_WEATHER
      }

      // проверка рассвета
      if (alarms[thisDay].State &&                                                                                          // день будильника
          thisTime >= (uint16_t)constrain(alarms[thisDay].Time - pgm_read_byte(&dawnOffsets[dawnMode]), 0, (24 * 60)) &&    // позже начала
          thisTime < (alarms[thisDay].Time + DAWN_TIMEOUT))                                                                 // раньше конца + минута
      {
        if (!manualOff)                                                   // будильник не был выключен вручную (из приложения или кнопкой)
        {
          // величина рассвета 0-255
          dawnPosition = (uint16_t) (255 * ((float)(thisFullTime - (alarms[thisDay].Time - pgm_read_byte(&dawnOffsets[dawnMode])) * 60) / (pgm_read_byte(&dawnOffsets[dawnMode]) * 60)));
          dawnPosition = dawnPosition < 255U ? dawnPosition : 255U;  //constrain(dawnPosition, 0, 255);
          for (uint8_t j = 5U; j > 0U; j--)
            if (dawnCounter >= j)
              dawnColor[j] = dawnColor[j - 1U];
          dawnColor[0] = CHSV(map(dawnPosition, 0, 255, 10, 35),
                           map(dawnPosition, 0, 255, 255, 170),
                           map(dawnPosition, 0, 255, 2, effectBrightnessToFastLED(DAWN_BRIGHT)));

          if (dawnCounter < 5U) dawnCounter++;
          
          // fill_solid(leds, NUM_LEDS, dawnColor);
          
          for (uint16_t i = 0U; i < NUM_LEDS; i++)
          leds[i] = dawnColor[i % 6U];
          FastLED.setBrightness(255);
          delay(1);
          FastLED.show();
          dawnFlag = 1;
#if USE_TM1637
          //blink_clock = true;
#endif
        }
#if USE_TM1637
        //else blink_clock = false;
#endif

        #if defined(ALARM_PIN) && defined(ALARM_LEVEL)                    // установка сигнала в пин, управляющий будильником
        if (thisTime == alarms[thisDay].Time)                             // установка, только в минуту, на которую заведён будильник
        {
          digitalWrite(ALARM_PIN, manualOff ? !ALARM_LEVEL : ALARM_LEVEL);// установка сигнала в зависимости от того, был ли отключен будильник вручную
        }
        #endif

        #if defined(MOSFET_PIN) && defined(MOSFET_LEVEL)                  // рассвет: включаем MOSFET только если рассвет не выключен вручную
        updateMosfetState();
        #endif
      }
      else
      {
        // не время будильника (ещё не начался или закончился по времени)
        if (dawnFlag != 0)
        {
          dawnFlag = 0;
          dawnCounter = 0;
          manualOff = false;
          for (uint8_t j = 0U; j < 6U; j++)
          dawnColor[j] = 0;
          #if USE_TM1637
          clockTicker_blink();
          #endif
          if (!ONflag) persistEffectSettingsBeforePowerOff();
          changePower();                                                  // выключение матрицы или установка яркости текущего эффекта в засисимости от того, была ли включена лампа до срабатывания будильника
        }
#if USE_TM1637
        //blink_clock = false;
#endif
        #if defined(ALARM_PIN) && defined(ALARM_LEVEL)                    // установка сигнала в пин, управляющий будильником
        digitalWrite(ALARM_PIN, !ALARM_LEVEL);
        #endif

        #if defined(MOSFET_PIN) && defined(MOSFET_LEVEL)                  // возвращаем MOSFET в состояние лампы/рассвета/заката
        updateMosfetState();
        #endif
      }
        
    #if USE_MP3_PLAYER
       if (mp3_player_connect == 4 && sunsetFlag == 1 && sunsetPosition <= 10) {
        first_entry = 1;
        delay(mp3_delay);
           esp_task_wdt_reset();
           first_entry = 0;
      }
    #endif  // USE_MP3_PLAYER
      
      // Проверка заката
       if (sunsets[thisDay].State &&                                                                                          // день заката
          thisTime >= sunsets[thisDay].Time &&                                                                                // позже начала
          thisTime < (sunsets[thisDay].Time + pgm_read_byte(&sunsetOffsets[sunsetMode])))                                     // раньше конца + минута
      {
        if (!manualsOff)                                                   // закат не был выключен вручную (из приложения или кнопкой)
        {
          // Величина заката 255-0 (обратный порядок для уменьшения яркости)
          sunsetPosition = (uint16_t) (255 * (1.0 - ((float)(thisFullTime - (sunsets[thisDay].Time * 60UL)) / (pgm_read_byte(&sunsetOffsets[sunsetMode]) * 60))));
          sunsetPosition = sunsetPosition < 255U ? sunsetPosition : 255U;
          for (uint8_t j = 5U; j > 0U; j--)
            if (sunsetCounter >= j)
              sunsetColor[j] = sunsetColor[j - 1U];
          sunsetColor[0] = CHSV(map(sunsetPosition, 0, 255, 10, 35),
                           map(sunsetPosition, 0, 255, 255, 170),
                           map(sunsetPosition, 0, 255, 2, effectBrightnessToFastLED(SUNSET_BRIGHT)));

          if (sunsetCounter < 5U) sunsetCounter++;
          
          for (uint16_t i = 0U; i < NUM_LEDS; i++)
          leds[i] = sunsetColor[i % 6U];
          FastLED.setBrightness(255);
          delay(1);
          FastLED.show();
          sunsetFlag = 1;
#if USE_TM1637
          //blink_clock = true;
#endif
        }
#if USE_TM1637
        //else blink_clock = false;
#endif

        #if defined(MOSFET_PIN) && defined(MOSFET_LEVEL)                  // закат: включаем MOSFET только если закат не выключен вручную
        updateMosfetState();
        #endif
      }
      else
      {
        // не время заката (ещё не начался или закончился по времени)
        if (sunsetFlag != 0)
        {
          sunsetFlag = 0;
          sunsetCounter = 0;
          manualsOff = false;
          for (uint8_t j = 0U; j < 6U; j++)
          sunsetColor[j] = 0;
          #if USE_TM1637
          clockTicker_blink();
          #endif
          ONflag = false;
          jsonWrite(configSetup, "Power", ONflag);
          persistEffectSettingsBeforePowerOff();
          changePower();
    }
        
#if USE_TM1637
        //blink_clock = false;
#endif

        #if defined(MOSFET_PIN) && defined(MOSFET_LEVEL)                  // не время заката: возвращаем MOSFET в состояние лампы/рассвета/заката
        updateMosfetState();
        #endif
      }
    jsonWrite(configSetup, "time", Get_Time(currentLocalTime));
    
    }
}

#ifdef USE_NTP
void resolveNtpServerAddress(bool &ntpServerAddressResolved)              // функция проверки подключения к интернету
{
  if (ntpServerAddressResolved)
  {
    return;
  }
  int err = WiFi.hostByName(NTP_ADDRESS, ntpServerIp);
  if (err!=1 || ntpServerIp[0] == 0 || ntpServerIp == IPAddress(255U, 255U, 255U, 255U)) 
  {
    #if GENERAL_DEBUG
    LOG.print(F("IP адрес NTP: "));
    LOG.println(ntpServerIp);
    #endif    
    LOG.println(F("\nПодключение к Интернету отсутствует\n"));
    ntpServerAddressResolved = false;
  }
  else
  {
    #if GENERAL_DEBUG
    LOG.print(F("IP адрес NTP: "));
    LOG.println(ntpServerIp);
    #endif

    LOG.println(F("\nПодключение к Интернету установлено\n"));
    ntpServerAddressResolved = true;
  }
}
#endif

void getFormattedTime(char *buf)
{
  //time_t currentLocalTime = localTimeZone.toLocal(timeClient.getEpochTime());
  time_t currentLocalTime = getCurrentLocalTime();
  sprintf_P(buf, PSTR("%02u:%02u:%02u"), hour(currentLocalTime), minute(currentLocalTime), second(currentLocalTime));
}

time_t getCurrentLocalTime()
{
  #if defined(USE_NTP) || defined(USE_MANUAL_TIME_SETTING) || defined(GET_TIME_FROM_PHONE)
    #if defined(USE_MANUAL_TIME_SETTING) || defined(GET_TIME_FROM_PHONE)
      static uint32_t milliscorrector;
    #endif

    if (timeSynched)
    {
      #if defined(USE_NTP) && defined(USE_MANUAL_TIME_SETTING) || defined(USE_NTP) && defined(GET_TIME_FROM_PHONE)
        if (milliscorrector > millis()
          #ifdef GET_TIME_FROM_PHONE
            && manualTimeShift + millis() / 1000UL < phoneTimeLastSync
          #endif
        ){
          manualTimeShift += 4294967; // защищаем время от переполнения millis()
          #ifdef GET_TIME_FROM_PHONE
            phoneTimeLastSync += 4294967; // а это, чтобы через 49 дней всё не заглючило
          #endif
        }
        milliscorrector = millis();
   
       if (ntpServerAddressResolved || (rtc_on && hasRtc))
          return localTimeZone.toLocal(getCurrentEpochTime());
        else    
          return millis() / 1000UL + manualTimeShift;
      #endif

      #if !defined(USE_NTP) && defined(USE_MANUAL_TIME_SETTING) || !defined(USE_NTP) && defined(GET_TIME_FROM_PHONE)
        if (milliscorrector > millis()
          #ifdef GET_TIME_FROM_PHONE
            && manualTimeShift + millis() / 1000UL < phoneTimeLastSync
          #endif
        ){
          manualTimeShift += 4294967; // защищаем время от переполнения millis()
          #ifdef GET_TIME_FROM_PHONE
            phoneTimeLastSync += 4294967; // а это, чтобы через 49 дней всё не заглючило
          #endif
        }
        milliscorrector = millis();
        return millis() / 1000UL + manualTimeShift;
      #endif

      #if defined(USE_NTP) && !defined(USE_MANUAL_TIME_SETTING) || defined(USE_NTP) && !defined(GET_TIME_FROM_PHONE)
        return localTimeZone.toLocal(getCurrentEpochTime());
      #endif
    }
      else
  #endif
        return millis() / 1000UL;
}

time_t getCurrentEpochTime() {
  #if USE_RTC
    if (rtc_on && hasRtc) {
    RtcDateTime now = Rtc.GetDateTime();
    return now.Epoch32Time();
    }
  #endif
  return timeClient.getEpochTime();
}

// Получение текущего времени
/*
String Get_Time(time_t LocalTime) {
 String Time = ""; // Строка для результатов времени
 Time += ctime(&LocalTime); // Преобразуем время в строку формата Thu Jan 19 00:55:35 2017
 int i = Time.indexOf(":"); //Ишем позицию первого символа :
 Time = Time.substring(i - 2, i + 6); // Выделяем из строки 2 символа перед символом : и 6 символов после
 return Time; // Возврашаем полученное время
}
*/

//+++++ Функция ctime() отсутствует в библиотеке time.h для ESP32 Поэтому замена от V.Matchenko +++++
String Get_Time(time_t LocalTime) {
  // Преобразование секунд во время (часы, минуты, секунды)
  int hours = (LocalTime % 86400L) / 3600;
  int minutes = (LocalTime % 3600) / 60;
  int seconds = LocalTime % 60;

  // Форматирование времени в строку "HH:MM:SS"
  char buffer[9]; // Достаточно места для строки "HH:MM:SS"
  snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", hours, minutes, seconds);
  return String(buffer);
}

#if USE_TM1637
static uint8_t tm1637BrightnessLevel(uint8_t brightness) {
  if (!brightness) return 0U;
  return (uint8_t)(((uint16_t)brightness * 7U + 127U) / 255U);
}

static void tm1637WriteBrightness(uint8_t brightness) {
  display.setBrightness(tm1637BrightnessLevel(brightness), brightness != 0U);
}

static uint8_t tm1637TargetBrightnessPercent() {
  if (!timeSynched) return tft_day_brightness;

  if (NIGHT_HOURS_START >= NIGHT_HOURS_STOP) {
    return (thisTime >= NIGHT_HOURS_START || thisTime <= NIGHT_HOURS_STOP)
      ? tft_night_brightness
      : tft_day_brightness;
  }

  return (thisTime >= NIGHT_HOURS_START && thisTime <= NIGHT_HOURS_STOP)
    ? tft_night_brightness
    : tft_day_brightness;
}

void clockTicker_blink()
{
  if (!tm1637_on) return;
  if (timeSynched && !DisplayFlag) {  
  
  //tm1637_brightness ();
  if (dawnFlag == 1 || sunsetFlag == 1)  //если рассвет или закат - мигаем  часами
  {
    if (tm1637TargetBrightnessPercent() == 0U) {
      DispBrightness = 0U;
      tm1637WriteBrightness(DispBrightness);
      return;
    }
    if (millis() - tmr_blink > 100) {
      tmr_blink = millis();
      tm1637WriteBrightness(DispBrightness);
        #if USE_WEATHER
          if (!(inClockWeatherMode && !showClock)) {
          display.displayClock(hours, last_minute);
         }
        #else
          display.displayClock(hours, last_minute);
        #endif
      if (DispBrightness >= 204) {
        aDirection = false;
      }
      if (DispBrightness < 51U ) {
        if (!DispBrightness)  DispBrightness=1;
        aDirection = true;
      }
      if (aDirection) DispBrightness+=51U; else DispBrightness-=51U;
    }
  }
  
  else {
        tm1637_brightness ();
        tm1637WriteBrightness(DispBrightness);
        display.displayClock(hours, last_minute);
      } 
  }    
}

void tm1637_brightness ()   {  // установка яркости в зависимости от  день/ночь
  DispBrightness = brightnessPercentToByte(tm1637TargetBrightnessPercent());
}

void TM1637_ApplyBrightnessNow() {
  if (!tm1637_on) return;
  tm1637_brightness();
  tm1637WriteBrightness(DispBrightness);
}

 #endif

#endif

void Save_File_Changes() {
    if (save_file_changes && millis() - timeout_save_file_changes >= SAVE_FILE_DELAY_TIMEOUT) {
        //writeFile("config.json", configSetup );
        //save_file_changes = 0;
        switch (save_file_changes) {
        case 1:
            saveConfig();
            save_file_changes = 0;
            break;
        case 2:
            save_alarms();
            save_sunsets();
            save_file_changes = 0;
            break;
        case 3:
            save_alarms();
            save_sunsets();
            saveConfig();
            save_file_changes = 0;
            break;
        case 4:
            cycle_get();
            save_file_changes = 0;
            break;
        case 5:
            cycle_get();
            saveConfig();
            save_file_changes = 0;
            break;
        case 6:
            cycle_get();
            save_alarms();
            save_sunsets();
            save_file_changes = 0;
            break;
        case 7:
            save_alarms();
            save_sunsets();
            cycle_get();
            saveConfig();
            save_file_changes = 0;
            break;
        }
    }
}
