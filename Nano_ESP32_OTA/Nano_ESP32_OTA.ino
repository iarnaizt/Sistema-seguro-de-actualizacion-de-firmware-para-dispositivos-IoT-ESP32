//! ----------------------------------------------------------
//!
//! @mainpage 
//!                 
//! @brief   Proyecto: Actualizacion de Nanos ESP32 via OTA
//! @date    Fecha:    
//! @author  
//!
//! @remarks Hardware: Arduino Nano ESP32
//!           
//!          NOTA (1):
//!           Para subir el programa al Arduino Nano ESP32 hacer:
//!             Con la alimentacion puesta, pulsar rapidamente el pulsador de RESET
//!             hasta que el led tricolor del Arduino se quede fijo, normalmente en
//!             color verde, entonces en el menu de herramientas poner las opciones 
//!             de la NOTA (2)
//!   
//!          NOTA (2):
//!           En el IDE de Arduino utilizar (DEBEN seleccionarse estas):
//!             Herramientas -> Placa:            Arduino Nano ESP32          
//!             Herramientas -> Puerto:           dfu puertos
//!             Herramientas -> Partition Scheme: With FAT partition (default)
//!             Herramientas -> USB Mode:         Debug mode (Hardware CDC)
//!             Herramientas -> Programador:      Esptool
//!             Subir ya el programa como se hace normalmente
//!
//! @version Versión de SW 1.0
//! @version Versión de IDE Arduino: 2.3.8
//!
//! @brief   
//!          
//! ----------------------------------------------------------

//! ----------------------------------------------------------
//!
//! @brief   Funcionalidad: Modulo principal de la Aplicacion
//!
//! @warning REVISADO --/--/----      
//! ----------------------------------------------------------

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "Nano_ESP32_OTA_CA.h"
#include <DHT.h>
#include <esp_ota_ops.h>
#include "Nano_ESP32_OTA_FIRMA.h"
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "Nano_ESP32_OTA.h"
#include <stdint.h>
#include <string.h>
#include <Update.h>


// -----------------------------------------------------------
//
// Variables Globales
//
// -----------------------------------------------------------

byte                   estadoPrograma;                              // Variable que contiene el estado del programa
byte                   modoLedRojo;                                 // Modo en el que se encuentra el led ROJO
byte                   modoLedVerde;                                // Modo en el que se encuentra el led VERDE 
byte                   flgReintentarCnx;                            // Flag para indicar si se esta intentado reconectar
byte                   mBlink;                                      // Variable asociada al parpadeo de los Leds
unsigned long int      timerBlink;                                  // Timer para generar el parpadeo de los Leds    
unsigned long int      timerDHT22;                                  // Timer para comprobar el sensor DHT22
unsigned long int      timerOTA;                                    // Timer para comprobar si hay actualizaciones OTA

DHT sensorTH(PIN_SE_DHT22, DHT22);                                  // Sensor de Temperatura/Humedad DHT22

const esp_partition_t* particionActiva;                             // Datos de la particion ACTIVA      
const esp_partition_t* particionAlternativa;                        // Datos de la particion Alternativa
                                                                    // Los campos de una estructura esp_partition_t son:
                                                                    //
                                                                    //  type (esp_partition_type_t):
                                                                    //  Es un tipo enumerado que representa la categoría general de la partición
                                                                    //  (si es de aplicación o de datos).
                                                                    //
                                                                    //  subtype (esp_partition_subtype_t):
                                                                    //  Es un tipo enumerado que indica el rol específico de la partición (por ejemplo, 
                                                                    //  si es la de fábrica, app_0, app_1, NVS, SPIFFS, etc.).
                                                                    //
                                                                    //  address (uint32_t):
                                                                    //  Es un entero sin signo de 32 bits. Guarda la dirección física de inicio
                                                                    //  de la partición en la memoria flash.
                                                                    //
                                                                    //  size (uint32_t):
                                                                    //  Es un entero sin signo de 32 bits. Indica el tamaño total de la partición en bytes.
                                                                    //
                                                                    //  label (char[17]):
                                                                    //  String de caracteres con un tamaño fijo de 17 bytes.
                                                                    //  Almacena el nombre asignado a la partición
                                                                    //
                                                                    //  encrypted (bool):
                                                                    //  Es un valor booleano que indica si la partición está protegida mediante el 
                                                                    //  cifrado de flash (flash encryption) del ESP32.

// -----------------------------------------------------------
//
// setup()
//
// -----------------------------------------------------------
void setup()
{
  
  espera(PAUSA_INICIAL_ESP32);                       // Pausa inicial NECESARIA para esperar a que el ESP32
                                                     // se estabilice en el arranque
  activar_WDT();                                     // Reactivar Watchdog
  
  pinMode(PIN_LED_ROJO   ,OUTPUT);
  pinMode(PIN_LED_VERDE  ,OUTPUT);
    
  Serial.begin(UART_VELOCIDAD_ESP32);
  sensorTH.begin();

  estadoPrograma = ESTADO_PROG_INI;

  modoLedRojo  = LED_ON;
  modoLedVerde = LED_OFF;
  mBlink       = false;
  timerBlink   = millis();

  obtenerInfoParticiones(); 
}



// -----------------------------------------------------------
//
// loop 
//
// -----------------------------------------------------------
void loop()
{
   esp_task_wdt_reset(); 

   set_Blink();
   actualizar_Leds();
      
   // --------------------------------------------------------
   //
   //
   // --------------------------------------------------------
   switch( estadoPrograma )
         {
           case ( ESTADO_PROG_INI ):
                { // --------------------------------------------------------
                  //
                  // Inicializacion del Dispositivo
                  //
                  // --------------------------------------------------------
                 
                  flgReintentarCnx  = false;
                                    
                  // --------------------------------------------------------
                  //
                  //   Aqui inicializaciones propias de la aplicacion
                  //                          .
                  //                          .
                  //                          .
                  // --------------------------------------------------------
                  if ( (particionActiva==NULL) || (particionAlternativa==NULL) )
                     {
                       cambiarEstadoPrograma(ESTADO_PROG_ERROR_PARTICIONES);
                     }
                  else
                     {
                       cambiarEstadoPrograma(ESTADO_PROG_CNX);
                     } 
                  
                  break;
                } 

           case ( ESTADO_PROG_CNX ):
                { // --------------------------------------------------------
                  //
                  // Conexion a WIFI 
                  //
                  // --------------------------------------------------------
                  
                  switch( cnx_WIFI() )
                        {
                          case ( WIFI_CONECTADO ):
                               { // ------------------------------------------
                                 // Conectado a una WIFI
                                 // ------------------------------------------

                                 #ifdef DEBUG
                                 Serial.print(MSG_IP);
                                 Serial.print(": ");
                                 Serial.println(WiFi.localIP());
                                 #endif
                                 
                                 espera(PAUSA_GENERAL*3);
                                                          
                                 modoLedRojo         = LED_OFF;
                                 modoLedVerde        = LED_ON;
                                 flgReintentarCnx    = false;
                                 timerDHT22          = millis();
                                 timerOTA            = millis();

                                 cambiarEstadoPrograma(ESTADO_PROG_OK);
                                 break;
                               }

                          case ( WIFI_ERROR ):
                               { // ------------------------------------------
                                 // NO se puede conectar a una WIFI
                                 // ------------------------------------------                                 
                                 cambiarEstadoPrograma(ESTADO_PROG_ERROR_WIFI);       
                                 break;
                               }
                               
                          case ( WIFI_CANCELADO ):
                               { // ------------------------------------------
                                 // Cancelado el intento de conexion WIFI
                                 // ------------------------------------------
                                 cambiarEstadoPrograma(ESTADO_PROG_INI);     
                                 break;
                               }                               
                        }
                  
                  break;
                } 

           case ( ESTADO_PROG_OK ):
                { // --------------------------------------------------------
                  //
                  // Estado NORMAL de funcionamiento del Dispositivo
                  //
                  // --------------------------------------------------------

                  if ( WiFi.status()==WL_CONNECTED )
                     {
                       actualizar_DHT22();
                       comprobar_OTA();
                     }
                  else
                     {
                       cambiarEstadoPrograma(ESTADO_PROG_ERROR_WIFI);  
                     }   

                  break;
                }            

           case ( ESTADO_PROG_ERROR_WIFI ):
                { // --------------------------------------------------------
                  //
                  // Error conectando a WIFI
                  // 
                  // --------------------------------------------------------
                  modoLedRojo      = LED_ON;
                  flgReintentarCnx = true;
                  espera(PAUSA_GENERAL*3);
                  cambiarEstadoPrograma(ESTADO_PROG_CNX);
                  break;
                } 
           
           case ( ESTADO_PROG_ERROR_PARTICIONES ):
                { // --------------------------------------------------------
                  //
                  // Error en las particiones PARTICIONES
                  // 
                  // --------------------------------------------------------
                  modoLedRojo = LED_BLINK;
      
      
      
                  break;
                } 

         }

}



// -----------------------------------------------------------
//
// void set_Blink(void) 
//
// -----------------------------------------------------------
void set_Blink(void)
{
  if ( (millis()-timerBlink)>PAUSA_BLINK )
     {
       timerBlink = millis(); 
       if ( mBlink==false ) { mBlink = true;  }
       else                 { mBlink = false; }
     }
}



// ----------------------------------------------------
//
// void espera(unsigned int t_delay)
//
// ----------------------------------------------------
void espera(unsigned int t_delay)
{
  unsigned long int vPausa;     
  
  vPausa = millis();

  while ( (millis()-vPausa)<t_delay )
        {
          
          esp_task_wdt_reset();

        } 
}



// ----------------------------------------------------
//
// void actualizar_Leds(void)
//
// ----------------------------------------------------
void actualizar_Leds(void)
{
  switch( modoLedRojo )
        {
          case ( LED_ON ):
               { 
                 digitalWrite(PIN_LED_ROJO,HIGH);
                 break;
               }  
          case ( LED_OFF ):
               {
                 digitalWrite(PIN_LED_ROJO,LOW);
                 break;
               }  
          case ( LED_BLINK ):
               { 
                 if ( mBlink==true ) { digitalWrite(PIN_LED_ROJO,HIGH); }
                 else                { digitalWrite(PIN_LED_ROJO,LOW);  } 
                 break;
               }
        }
  
  switch( modoLedVerde )
        {
          case ( LED_ON ):
               { 
                 digitalWrite(PIN_LED_VERDE,HIGH);
                 break;
               }  
          case ( LED_OFF ):
               {
                 digitalWrite(PIN_LED_VERDE,LOW);
                 break;
               }  
          case ( LED_BLINK ):
               { 
                 if ( mBlink==true ) { digitalWrite(PIN_LED_VERDE,HIGH); }
                 else                { digitalWrite(PIN_LED_VERDE,LOW);  } 
                 break;
               }
        }
}



// ----------------------------------------------------
//
// void cambiarEstadoPrograma(int estadoID )
//
// ----------------------------------------------------
void cambiarEstadoPrograma(int estadoID )
{
  if ( estadoPrograma!=estadoID )
     {
       estadoPrograma = estadoID;

       #ifdef DEBUG
       Serial.println(getEstadoPrograma());
       #endif     
     }
}



// ----------------------------------------------------
//
// const char* getEstadoPrograma(void)
//
// ----------------------------------------------------
const char* getEstadoPrograma(void)
{
  const char* estadoP;

  estadoP = "";

  switch(estadoPrograma) 
        {
          case ( ESTADO_PROG_DEFECTO           ): { estadoP = MSG_ESTADO_PROG_DEFECTO;           break; }
          case ( ESTADO_PROG_INI               ): { estadoP = MSG_ESTADO_PROG_INI;               break; }   
          case ( ESTADO_PROG_CNX               ): { estadoP = MSG_ESTADO_PROG_CNX;               break; }
          case ( ESTADO_PROG_OK                ): { estadoP = MSG_ESTADO_PROG_OK;                break; }
          case ( ESTADO_PROG_STOP              ): { estadoP = MSG_ESTADO_PROG_STOP;              break; }
          case ( ESTADO_PROG_ERROR_WIFI        ): { estadoP = MSG_ESTADO_PROG_ERROR_WIFI;        break; }
          case ( ESTADO_PROG_ERROR_PARTICIONES ): { estadoP = MSG_ESTADO_PROG_ERROR_PARTICIONES; break; }
        }
  
  return( estadoP );
}



// ----------------------------------------------------
//
// void actualizar_DHT22(void)
//
// ----------------------------------------------------
void actualizar_DHT22(void)
{
  float vTE;
  float vHU;
  float vHI;

  if ( (millis()-timerDHT22)>PAUSA_ACTUALIZAR_DHT22 )
     { // ----------------------------------------------------
       //
       // ----------------------------------------------------
       
       vTE = sensorTH.readTemperature();
       vHU = sensorTH.readHumidity();

       if ( isnan(vTE) ) { vTE = VALOR_SENSOR_ERROR; }
       if ( isnan(vHU) ) { vHU = VALOR_SENSOR_ERROR; }
       if ( vTE!=VALOR_SENSOR_ERROR && vHU!=VALOR_SENSOR_ERROR ) { vHI = sensorTH.computeHeatIndex(vTE, vHU, false); }
       else                                                      { vHI = VALOR_SENSOR_ERROR;                         }

       Serial.printf("\nTemperatura: %.1fC", vTE);
       Serial.printf("\nHumedad: %.1f%%",vHU);          
       Serial.printf("\nS. Termica: %.1fC",vHI);          

       timerDHT22 = millis();
     }
}



// ----------------------------------------------------
//
// bool sincronizarHoraTLS(void)
// La fecha valida es necesaria para comprobar vigencia del certificado.
// El valor minimo equivale al 01/01/2026 UTC.
// Si la red no tiene salida a Internet, configurar NTP local en el .h.
// La función tiene un objetivo concreto:
// Asegurarse de que el reloj interno del ESP32 contiene una fecha y hora razonablemente válidas antes de establecer una conexión HTTPS.
// 
//Esto es necesario porque los certificados TLS tienen un período de validez definido por dos fechas:
// - Not Before: fecha a partir de la cual el certificado es válido.
//- Not After: fecha de caducidad del certificado.
// ----------------------------------------------------
bool sincronizarHoraTLS(void)
{
  if (WiFi.status() != WL_CONNECTED) return false;

//! Devuelve la fecha y hora actuales del sistema como un número de segundos transcurridos desde el 1 de enero de 1970 a las 00:00:00 UTC.
//! En formato Unix timestamp.
  if (time(nullptr) >= 1767225600) return true;

  #ifdef DEBUG
  Serial.println("\nTLS: sincronizando reloj por NTP...");
  #endif

//! Parámetro	Valor	Significado
//! Primero	0	Desplazamiento horario respecto a UTC, en segundos
//! Segundo	0	Ajuste adicional de horario de verano, en segundos
//! Tercero	SERVIDOR_NTP_1	Servidor NTP principal
//! Cuarto	SERVIDOR_NTP_2	Servidor NTP alternativo
  configTime(0, 0, SERVIDOR_NTP_1, SERVIDOR_NTP_2);

  for (int i = 0; i < 30; ++i)
  {
    esp_task_wdt_reset();
    if (time(nullptr) >= 1767225600)
    {
      #ifdef DEBUG
      Serial.println("TLS: reloj sincronizado");
      #endif
      return true;
    }
    delay(500);
  }

  #ifdef DEBUG
  Serial.println("TLS: sin hora valida; no se permite HTTPS");
  #endif
  return false;
}



// ----------------------------------------------------
//
// void comprobar_OTA(void)
//
// ----------------------------------------------------
void comprobar_OTA(void)
{
  String           versionServidor;
  String           versionActual;
  bool             resultado;
  size_t           longitudManifiesto;
  size_t           longitudFirma;
  DatosFirmwareOTA datos;
 
 // ----------------------------------------------------
 // Buffers estaticos para evitar desbordamiento
 // de la pila de loopTask
 // ----------------------------------------------------
 static uint8_t manifiesto[OTA_MANIFIESTO_MAX_BYTES];
 static uint8_t firma     [OTA_FIRMA_MAX_BYTES];

  if ( (millis() - timerOTA) > PAUSA_ACTUALIZAR_OTA )
     {
       // ----------------------------------------------------
       // Temporizado, comprueba si hay una nueva version
       // de firmware mediante el manifiesto firmado
       // ----------------------------------------------------

       resultado = false;

       longitudManifiesto = 0;
       longitudFirma = 0;

       #ifdef DEBUG
       Serial.println();
       Serial.println("=== COMPROBACION OTA FIRMADA ===");
       #endif

       // ----------------------------------------------------
       // 1. Comprobar conexion WiFi
       // ----------------------------------------------------

       if ( WiFi.status()!=WL_CONNECTED )
          {
            #ifdef DEBUG
            Serial.println("OTA: ERROR WiFi desconectado");
            #endif

            timerOTA = millis();
            return;
          }

       // ----------------------------------------------------
       // 2. Verificar sincronizacion del reloj TLS
       // ----------------------------------------------------

       if ( !sincronizarHoraTLS() )
          {
            #ifdef DEBUG
            Serial.println("OTA: ERROR reloj TLS no sincronizado");
            #endif

            timerOTA = millis();
            return;
          }

       // ----------------------------------------------------
       // 3. Descargar firmware.json mediante HTTPS
       // ----------------------------------------------------

       resultado = descargarManifiestoOTA(manifiesto,sizeof(manifiesto),longitudManifiesto );

       if ( resultado==false )
          {
            #ifdef DEBUG
            Serial.println("OTA: ERROR descargando manifiesto");
            #endif

            timerOTA = millis();
            return;
          }

       // ----------------------------------------------------
       // 4. Descargar firmware.sig mediante HTTPS
       // ----------------------------------------------------

       resultado = descargarFirmaOTA(firma,sizeof(firma),longitudFirma );

       if ( resultado==false )
          {
            #ifdef DEBUG
            Serial.println("OTA: ERROR descargando firma");
            #endif

            timerOTA = millis();
            return;
          }

       // ----------------------------------------------------
       // 5. Verificar firma digital ECDSA P-256
       // ----------------------------------------------------

       resultado = verificarFirmaManifiesto(manifiesto,longitudManifiesto,firma,longitudFirma);

       if ( resultado==false )
          {
            #ifdef DEBUG
            Serial.println("OTA: ERROR firma digital invalida");
            #endif

            timerOTA = millis();
            return;
          }

       #ifdef DEBUG
       Serial.println("OTA: Firma digital verificada correctamente");
       #endif

       // ----------------------------------------------------
       // 6. Extraer datos del manifiesto firmado
       // ----------------------------------------------------

       resultado = extraerDatosManifiestoOTA(manifiesto,longitudManifiesto,datos);

       if ( resultado==false )
          {
            #ifdef DEBUG
            Serial.println("OTA: ERROR formato manifiesto");
            #endif

            timerOTA = millis();
            return;
          }

       // ----------------------------------------------------
       // 7. Obtener versiones
       // ----------------------------------------------------

       versionServidor = datos.version;
       versionActual   = IDE_VERSION_ACTUAL;

       #ifdef DEBUG
       Serial.printf("\nOTA: Version instalada=%s",versionActual.c_str());
       Serial.printf("\nOTA: Version publicada=%s",versionServidor.c_str());
       Serial.printf("\nOTA: Tamano firmware=%lu bytes",(unsigned long)datos.size);
       #endif

       // ----------------------------------------------------
       // 8. Comparar version publicada con instalada
       // ----------------------------------------------------

       switch ( compararVersiones(versionActual,versionServidor) )
              {
                case 0:
                   {
                     // Versiones iguales
                     #ifdef DEBUG
                     Serial.println("\nOTA: Firmware actualizado");
                     #endif
                     break;
                   }

                case 1:
                   {
                     // Version del servidor MENOR
                     #ifdef DEBUG
                     Serial.println("\nOTA: Version publicada anterior");
                     #endif
                     break;
                   }

                case 2:
                   {
                     // ----------------------------------------------------
                     // Version del servidor MAYOR
                     // El manifiesto ya tiene su firma verificada
                     // ----------------------------------------------------

                     #ifdef DEBUG
                     Serial.println("\nOTA: Nueva version disponible");
                     #endif

                     // ----------------------------------------------------
                     // Descargar firmware y comprobar SHA-256
                     // antes de activar la nueva particion OTA
                     // ----------------------------------------------------

                     if ( actualizarFirmware(datos)==false )
                        {
                          #ifdef DEBUG
                          Serial.println("\nOTA: ERROR actualizando firmware firmado" );
                          #endif
                        }
                     break;
                   }
                   
                default:
                   {
                     // Resultado inesperado
                     resultado = false;

                     #ifdef DEBUG
                     Serial.println("\nOTA: ERROR comparando versiones");
                     #endif
                     break;
                   }
              }

       // ----------------------------------------------------
       // 9. Actualizar temporizador OTA
       // ----------------------------------------------------

       timerOTA = millis();
     }
}



// ----------------------------------------------------
//
// void obtenerInfoParticiones(void)
//
// particionActiva:    Datos de partición activa
// particionSiguiente: Datos de partición Alternativa
// ----------------------------------------------------
void obtenerInfoParticiones(void)
{

   particionActiva      = esp_ota_get_running_partition();
   particionAlternativa = esp_ota_get_next_update_partition(NULL);

   #ifdef DEBUG
   // ----------------------------------------------------
   // Info de la particion ACTIVA
   // ----------------------------------------------------
   Serial.printf("\n");
   Serial.printf("------------------------------\n");
   if ( particionActiva!=NULL )
      {
        Serial.printf("Particion activa: %s\n", particionActiva->label);
        Serial.printf("Direccion en Flash: 0x%08X\n", (uint32_t)particionActiva->address);
        Serial.printf("Particion: %lu Bytes\n"      , (uint32_t)particionActiva->size);
        if ( particionActiva->encrypted==true ) { Serial.printf("Particion Encriptada: SI\n"); }
        else                                    { Serial.printf("Particion Encriptada: NO\n"); }
      }
   else
      {
        Serial.printf("No se pudo obtener la partición en ejecución.");
      }
   Serial.printf("------------------------------\n");

   // ----------------------------------------------------
   // Info de la particion DESTINO ALTERNATIVO
   // ----------------------------------------------------
   Serial.printf("\n");
   Serial.printf("------------------------------\n");
   if ( particionAlternativa!=NULL )
      {
        Serial.printf("\n");
        Serial.printf("Particion alternativa: %s\n", particionAlternativa->label);
        Serial.printf("Direccion en Flash: 0x%08X\n", (uint32_t)particionAlternativa->address);
        Serial.printf("Particion: %lu Bytes\n"      , (uint32_t)particionAlternativa->size);
        if ( particionAlternativa->encrypted==true ) { Serial.printf("Particion Encriptada: SI\n"); }
        else                                         { Serial.printf("Particion Encriptada: NO\n"); }
      }
   else
      {
        Serial.printf("No se pudo obtener la partición alternativa.");
      }
   Serial.printf("------------------------------\n");

   // ----------------------------------------------------
   // Info de la version actual
   // ----------------------------------------------------
   Serial.printf("\nNano ESP32, Version %s\n", IDE_VERSION_ACTUAL);

   #endif


}


// ----------------------------------------------------
//
// int actualizarFirmware(HTTPClient* ptrHttp)
//
// ----------------------------------------------------
// ----------------------------------------------------
// Buffer estatico para evitar consumir pila
// ----------------------------------------------------

static uint8_t buffer[1024];

int actualizarFirmware(const DatosFirmwareOTA& datos)
{
  String                 urlFirmware;
  WiFiClientSecure       descarga;
  HTTPClient             httpFirmware;
  mbedtls_sha256_context contextoSHA;
  uint8_t                hashCalculado[32];
  bool                   resultado          = false;
  bool                   otaIniciada        = false;
  bool                   wdtRetirado        = false;
  uint32_t               bytesRecibidos     = 0;
  uint32_t               ultimoDato         = 0;
  int                    porcentajeAnterior = -1;

  // ----------------------------------------------------
  // 1. Construir URL del firmware
  // ----------------------------------------------------

  urlFirmware  = String("https://");
  urlFirmware += String(SERVIDOR_ACTUALIZACIONES_DNS);
  urlFirmware += String(":");
  urlFirmware += String(SERVIDOR_ACTUALIZACIONES_PUERTO);
  urlFirmware += String("/");
  urlFirmware += String(SERVIDOR_CARPETA_FIRMWARE);
  urlFirmware += String("/");
  urlFirmware += String(IDE_FICHERO_FIRMWARE);

  #ifdef DEBUG
  Serial.println();
  Serial.println("=== ACTUALIZACION OTA FIRMADA ===");

  Serial.printf("OTA: Firmware: %s\n",urlFirmware.c_str());
  Serial.printf("OTA: Version: %s\n",datos.version.c_str());
  Serial.printf("OTA: Tamano esperado: %lu bytes\n",(unsigned long)datos.size);
  #endif

  // ----------------------------------------------------
  // 2. Comprobar WiFi y sincronizacion del reloj
  // ----------------------------------------------------

  if (WiFi.status() != WL_CONNECTED)
  {
    #ifdef DEBUG
    Serial.println("OTA: ERROR WiFi desconectado");
    #endif

    return false;
  }

  if (!sincronizarHoraTLS())
  {
    #ifdef DEBUG
    Serial.println("OTA: ERROR reloj TLS no sincronizado");
    #endif

    return false;
  }

  if (datos.size == 0)
  {
    #ifdef DEBUG
    Serial.println("OTA: ERROR tamano firmware invalido");
    #endif

    return false;
  }

  // ----------------------------------------------------
  // 3. Comprobar particion OTA disponible
  // ----------------------------------------------------
  
  if ( particionAlternativa==nullptr )
     {
       #ifdef DEBUG
       Serial.println("OTA: ERROR particion OTA no encontrada");
       #endif
       return false;
     }

  if ( datos.size > particionAlternativa->size )
     {
       #ifdef DEBUG
       Serial.println("OTA: ERROR firmware mayor que la particion OTA" );
       #endif
       return false;
     }

  // ----------------------------------------------------
  // 4. Comprobar disponibilidad del fichero
  // ----------------------------------------------------

  if (!testFichero(urlFirmware))
  {
    #ifdef DEBUG
    Serial.println("OTA: ERROR firmware.bin inaccesible por HTTPS");
    #endif

    return false;
  }

  // ----------------------------------------------------
  // 5. Configurar conexion HTTPS
  // ----------------------------------------------------

  descarga.setCACert(OTA_CA_CERT);

  httpFirmware.setTimeout(TIMEOUT_HTTP);
  httpFirmware.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

  if (!httpFirmware.begin(descarga, urlFirmware))
  {
    #ifdef DEBUG
    Serial.println("OTA: ERROR iniciando conexion HTTPS");
    #endif

    return false;
  }

  // ----------------------------------------------------
  // 6. Configurar autenticacion HTTP Basic
  // ----------------------------------------------------

  enviarUsuario(&httpFirmware);

  httpFirmware.addHeader("Accept-Encoding","identity");

  // ----------------------------------------------------
  // 7. Inicializar SHA-256
  // ----------------------------------------------------

  mbedtls_sha256_init(&contextoSHA);

  // ----------------------------------------------------
  // 8. Descargar e instalar en particion inactiva
  // ----------------------------------------------------

  do
  {
    // --------------------------------------------------
    // 8.1 Realizar GET del firmware
    // --------------------------------------------------

    int codigoHTTP = httpFirmware.GET();

    if (codigoHTTP != HTTP_CODE_OK)
      {
        #ifdef DEBUG
        Serial.printf("OTA: ERROR GET firmware.bin: HTTP %d\n",codigoHTTP );
        #endif
        break;
      }

    // --------------------------------------------------
    // 8.2 Comprobar Content-Length
    // --------------------------------------------------

    int tamanoHTTP = httpFirmware.getSize();

    if ( tamanoHTTP <= 0 || (uint32_t)tamanoHTTP != datos.size )
       {
         #ifdef DEBUG
         Serial.printf("OTA: ERROR tamano HTTP (%d) diferente al manifiesto (%lu)\n",tamanoHTTP,(unsigned long)datos.size );
         #endif
         break;
       }

    // --------------------------------------------------
    // 8.3 Obtener flujo de descarga
    // --------------------------------------------------

    WiFiClient* flujo = httpFirmware.getStreamPtr();

    if ( flujo == nullptr )
      {
        #ifdef DEBUG
        Serial.println("OTA: ERROR obteniendo flujo HTTPS");
        #endif
        break;
      }

    flujo->setTimeout(TIMEOUT_HTTP);

    // --------------------------------------------------
    // 8.4 Inicializar calculo SHA-256
    // --------------------------------------------------

    if ( mbedtls_sha256_starts_ret(&contextoSHA, 0) != 0 )
       {
         #ifdef DEBUG
         Serial.println("OTA: ERROR inicializando SHA-256");
         #endif
         break;
       }

    // --------------------------------------------------
    // 8.5 Retirar temporalmente el watchdog
    // --------------------------------------------------

    esp_err_t estadoWDT = esp_task_wdt_delete(NULL);

    if (estadoWDT != ESP_OK)
      {
        #ifdef DEBUG
        Serial.printf("OTA: ERROR retirando tarea del WDT (%d)\n",(int)estadoWDT );
        #endif
        break;
      }

    wdtRetirado = true;

    // --------------------------------------------------
    // 8.6 Preparar particion OTA
    // --------------------------------------------------

    if (!Update.begin(datos.size, U_FLASH))
    {
      #ifdef DEBUG
      Serial.println("OTA: ERROR Update.begin()");
      Update.printError(Serial);
      #endif

      break;
    }

    otaIniciada = true;

    #ifdef DEBUG
    Serial.println("OTA: Descarga e instalacion iniciadas");
    #endif

    ultimoDato = millis();

    // --------------------------------------------------
    // 8.7 Descargar firmware en bloques
    // --------------------------------------------------

    while (bytesRecibidos < datos.size)
    {
      // Comprobar WiFi
      if (WiFi.status() != WL_CONNECTED)
         {
           #ifdef DEBUG
           Serial.println("\nOTA: ERROR WiFi desconectado");
           #endif
           break;
         }

      int disponibles = flujo->available();

      if ( disponibles > 0 )
         {
           size_t restantes = datos.size - bytesRecibidos;
           size_t cantidad  = sizeof(buffer);

           if (cantidad > restantes)
              {
                cantidad = restantes;
              }

           if (cantidad > (size_t)disponibles)
              {
                cantidad = (size_t)disponibles;
              }

           // ----------------------------------------------
           // Leer bloque del servidor
           // ----------------------------------------------

           size_t leidos = flujo->readBytes((char*)buffer,cantidad);

           if ( leidos==0 )
              {
                #ifdef DEBUG
                Serial.println("\nOTA: ERROR leyendo firmware");
                #endif
                break;
              }

           ultimoDato = millis();

           // ----------------------------------------------
           // Escribir bloque en particion OTA inactiva
           // ----------------------------------------------

           size_t escritos = Update.write(buffer,leidos );

           if (escritos != leidos)
              {
                #ifdef DEBUG
                Serial.println("\nOTA: ERROR escribiendo firmware");
                Update.printError(Serial);
                #endif
                break;
              }

           // ----------------------------------------------
           // Actualizar SHA-256 del bloque recibido
           // ----------------------------------------------

           if ( mbedtls_sha256_update_ret(&contextoSHA,buffer,leidos) != 0 )
              {
                #ifdef DEBUG
                Serial.println("\nOTA: ERROR calculando SHA-256");
                #endif
                break;
              }

           bytesRecibidos += leidos;

           // ----------------------------------------------
           // Mostrar progreso sin repetir porcentajes
           // ----------------------------------------------

           int porcentaje = (int)((100ULL * bytesRecibidos) / datos.size );

           if (porcentaje != porcentajeAnterior)
              {
                porcentajeAnterior = porcentaje;

                #ifdef DEBUG
                Serial.printf("OTA: %d %%\n",porcentaje);
                #endif
              }
         }
      else
         {
           // ----------------------------------------------
           // Detectar conexion cerrada
           // ----------------------------------------------

           if (!httpFirmware.connected())
              {
                #ifdef DEBUG
                Serial.println("\nOTA: ERROR conexion HTTPS interrumpida" );
                #endif
                break;
              }

           // ----------------------------------------------
           // Detectar tiempo de espera agotado
           // ----------------------------------------------

           if ( (millis() - ultimoDato) >= TIMEOUT_HTTP )
              {
                #ifdef DEBUG
                Serial.println("\nOTA: ERROR timeout descargando firmware");
                #endif
                break;
              }

           delay(1);
         }
    }

    // --------------------------------------------------
    // 8.8 Verificar numero real de bytes recibidos
    // --------------------------------------------------

    if ( bytesRecibidos != datos.size )
       {
         #ifdef DEBUG
         Serial.printf("OTA: ERROR descarga incompleta (%lu/%lu)\n",(unsigned long)bytesRecibidos,(unsigned long)datos.size);
         #endif
         break;
       } 

    // --------------------------------------------------
    // 8.9 Finalizar calculo SHA-256
    // --------------------------------------------------

    if ( mbedtls_sha256_finish_ret(&contextoSHA,hashCalculado) != 0 )
       {
         #ifdef DEBUG
         Serial.println("OTA: ERROR finalizando SHA-256");
         #endif
         break;
       }

    // --------------------------------------------------
    // 8.10 Comparar hash con el manifiesto firmado
    // --------------------------------------------------

    if ( memcmp(hashCalculado,datos.sha256,sizeof(hashCalculado)) != 0 )
      {
        #ifdef DEBUG
        Serial.println("\nOTA: ERROR SHA-256 del firmware NO coincide" );
        #endif

        break;
      }

    #ifdef DEBUG
    Serial.println("\nOTA: SHA-256 verificado CORRECTAMENTE");
    #endif

    // --------------------------------------------------
    // 8.11 Finalizar y activar particion OTA
    // --------------------------------------------------

    // Solo llegamos aqui si:
    // - La descarga esta completa
    // - El tamano coincide
    // - El SHA-256 coincide con el manifiesto firmado

    if (!Update.end(false))
       {
         #ifdef DEBUG
         Serial.println("OTA: ERROR Update.end()");
         Update.printError(Serial);
         #endif
         break;
       }

    otaIniciada = false;
    resultado = true;

    #ifdef DEBUG
    Serial.println("OTA: Firmware instalado correctamente");
    #endif

  } while (false);

  // ----------------------------------------------------
  // 9. Abortar instalacion si ha ocurrido un error
  // ----------------------------------------------------

  if ( !resultado && otaIniciada )
     {
       Update.abort();

       #ifdef DEBUG
       Serial.println("OTA: Actualizacion abortada; firmware anterior conservado" );
       #endif
     }  

  // ----------------------------------------------------
  // 10. Liberar recursos SHA-256
  // ----------------------------------------------------

  mbedtls_sha256_free(&contextoSHA);

  // ----------------------------------------------------
  // 11. Cerrar conexion HTTPS
  // ----------------------------------------------------

  httpFirmware.end();

  // ----------------------------------------------------
  // 12. Restaurar tarea del watchdog
  // ----------------------------------------------------

  if (wdtRetirado)
  {
    esp_err_t estadoWDT = esp_task_wdt_add(NULL);

    if (estadoWDT != ESP_OK)
       {
         #ifdef DEBUG
         Serial.printf("OTA: ERROR reactivando WDT (%d)\n",(int)estadoWDT );
         #endif
       }
  }

  // ----------------------------------------------------
  // 13. Reiniciar si la actualizacion fue correcta
  // ----------------------------------------------------

  if ( resultado )
     {
       Serial.println("OTA: Reiniciando Nano ESP32...");

       Serial.flush();
       delay(200);

       ESP.restart();
     }

  return resultado;
}



// ----------------------------------------------------
//
// int testFichero(String urlFichero)
// Retorna:
//  true  El fichero SI existe en el servidor
//  false El fichero NO existe en el servidor
//
// ----------------------------------------------------
int testFichero(String urlFichero)
{
  WiFiClientSecure clienteVerificacion;
  HTTPClient       http;
  bool             resultado;
  int              codigoHTTP;

  resultado = false;

  if (WiFi.status() != WL_CONNECTED || !sincronizarHoraTLS())
    {
      return false;
    }

  clienteVerificacion.setCACert(OTA_CA_CERT);
  http.setTimeout(TIMEOUT_HTTP);

  #ifdef DEBUG
  Serial.println("\nOTA: Comprobando fichero por HTTPS");
  Serial.println(urlFichero);
  #endif

  if (http.begin(clienteVerificacion, urlFichero)==true )
     {
       enviarUsuario(&http);                  // Autenticacion HTTP Basic
       codigoHTTP = http.sendRequest("HEAD"); // Comprobacion de existencia del fichero

       switch ( codigoHTTP )
              {
                case HTTP_CODE_OK:
                   {
                     resultado = true;
 
                     #ifdef DEBUG
                     Serial.println("OTA: Fichero encontrado (HTTP 200)");
                     #endif
                     break;
                   }

                case HTTP_CODE_UNAUTHORIZED:
                   {
                     #ifdef DEBUG
                     Serial.println("OTA: ERROR usuario o clave incorrectos (HTTP 401)");
                     #endif
                     break;
                   }

                case HTTP_CODE_NOT_FOUND:
                   {
                     #ifdef DEBUG
                     Serial.println("OTA: Fichero no encontrado (HTTP 404)");
                     #endif
                     break;
                   }

                default:
                   {
                     #ifdef DEBUG
                     Serial.printf("OTA: HEAD devolvio %d (%s)\n",codigoHTTP,HTTPClient::errorToString(codigoHTTP).c_str() );
                     #endif
                     break;
                   }
              }

       http.end();
     }
  else
     {
       #ifdef DEBUG
       Serial.println("OTA: No se pudo iniciar HTTPS para HEAD");
       #endif
     }

  clienteVerificacion.stop();

  return resultado;
}



// ----------------------------------------------------
//
// int compararVersiones(String A, String B)
// Compara dos Strings que representan versiones en  el 
// formato X.X.X
// Retorna:
//  0 Las dos versiones son iguales
//  1 La version del String A es mayor que la del B
//  2 La version del String B es mayor que la del A
// ----------------------------------------------------
int compararVersiones(String A, String B)
{
  // Eliminar espacios y saltos de línea
  A.trim();
  B.trim();
  
  // -----------------------------------------
  // Si las cadenas son idénticas tras el trim
  // retorna 0
  // -----------------------------------------
  if ( A==B )
     {
       return 0;
     }

  // -----------------------------------------
  // Variables para almacenar los tres
  // componentes de cada versión
  // -----------------------------------------
  int majorA = 0, minorA = 0, patchA = 0;
  int majorB = 0, minorB = 0, patchB = 0;
  int primerPunto;
  int segundoPunto;

  // -----------------------------------------
  // Extraer los números de la versión A
  // -----------------------------------------
  primerPunto  = A.indexOf('.');
  segundoPunto = A.indexOf('.', primerPunto + 1);
  
  majorA = A.substring(0, primerPunto).toInt();
  minorA = A.substring(primerPunto + 1, segundoPunto).toInt();
  patchA = A.substring(segundoPunto + 1).toInt();

  // -----------------------------------------
  // Extraer los números de la versión B
  // -----------------------------------------
  primerPunto  = B.indexOf('.');
  segundoPunto = B.indexOf('.', primerPunto + 1);
  
  majorB = B.substring(0, primerPunto).toInt();
  minorB = B.substring(primerPunto + 1, segundoPunto).toInt();
  patchB = B.substring(segundoPunto + 1).toInt();

  // -----------------------------------------
  // Comparación de izquierda a derecha
  // Comparar dígito Mayor
  // -----------------------------------------
  if (majorA > majorB) return 1;
  if (majorA < majorB) return 2;

  // -----------------------------------------
  // Si los Mayores son iguales
  // comparar dígito Menor
  // -----------------------------------------
  if (minorA > minorB) return 1;
  if (minorA < minorB) return 2;

  // -----------------------------------------
  // Si los Menores son iguales
  // comparar Parche
  // -----------------------------------------
  if (patchA > patchB) return 1;
  if (patchA < patchB) return 2;

  // -----------------------------------------
  // Por si acaso algún formato fuera extraño
  // pero equivalente numéricamente (ej: 1.0 y 1.0.0)
  // -----------------------------------------
  return 0; 
}



// ----------------------------------------------------
// void activar_WDT(void)
// Reactivar el Wacthdog detectando la versión real del
// ESP32 en el IDE
// ----------------------------------------------------
void activar_WDT(void)
{
  
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  // --------------------------------------------------
  // El entorno usa ESP32 Core v3.0 o superior
  // (Usa la estructura moderna)
  // --------------------------------------------------
  esp_task_wdt_config_t twdt_config =
  {
    .timeout_ms     = PAUSA_WATCHDOG_ESP32 * 1000  ,  // Segundos a milisegundos
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,  // Vigila todos los núcleos
    .trigger_panic  = true                            // Reinicia si se congela
  };
  esp_task_wdt_init(&twdt_config); 
  #else
  // --------------------------------------------------
  // El entorno usa ESP32 Core v2.0.x o anterior
  // El primer parámetro es en SEGUNDOS, el segundo
  // activa el reinicio automático (panic)
  // --------------------------------------------------
  esp_task_wdt_init(PAUSA_WATCHDOG_ESP32, true); 
  #endif

  esp_task_wdt_add(NULL); 

}



// ----------------------------------------------------
//
// bool verificarFirmaManifiesto(
//                                const uint8_t* manifiesto,
//                                size_t         longitudManifiesto,
//                                const uint8_t* firma,
//                                size_t         longitudFirma
//                              )
//
// ----------------------------------------------------
bool verificarFirmaManifiesto(const uint8_t* manifiesto,size_t longitudManifiesto,const uint8_t* firma,size_t longitudFirma)
{
  if ( manifiesto         == nullptr ||
       firma              == nullptr ||
       longitudManifiesto == 0       ||
       longitudFirma      == 0       ||
       longitudManifiesto > 4096     ||
       longitudFirma      > 256
     )
     {
       return false;
     }

  mbedtls_pk_context clave;
  mbedtls_pk_init(&clave);

  // Cargar clave publica ECDSA P-256
  int resultado = mbedtls_pk_parse_public_key(&clave,(const unsigned char*)OTA_FIRMA_CLAVE_PUBLICA,strlen(OTA_FIRMA_CLAVE_PUBLICA) + 1 );

  if ( resultado != 0 )
     {
       #ifdef DEBUG
       Serial.printf("\nOTA: ERROR cargando clave publica (%d)",resultado);
       #endif

       mbedtls_pk_free(&clave);
       return false;
     }

  // Comprobar que la clave es de tipo EC
  if ( !mbedtls_pk_can_do(&clave, MBEDTLS_PK_ECKEY) )
     {
       mbedtls_pk_free(&clave);
       return false;
     }

  // Calcular SHA-256 de los bytes exactos del manifiesto
  uint8_t hash[32];

  resultado = mbedtls_sha256_ret( manifiesto,longitudManifiesto,hash,0);

  if (resultado != 0)
     {
       mbedtls_pk_free(&clave);
       return false;
     }

  // Verificar firma ECDSA ASN.1 DER
  resultado = mbedtls_pk_verify(&clave,MBEDTLS_MD_SHA256,hash,sizeof(hash),firma,longitudFirma);

  mbedtls_pk_free(&clave);

  if ( resultado != 0 )
     {
       #ifdef DEBUG
       Serial.printf("\nOTA: ERROR firma digital invalida (%d)",resultado);
       #endif
       return false;
     }

  #ifdef DEBUG
  Serial.println("\nOTA: Firma digital del manifiesto CORRECTA");
  #endif

  return true;
}



// ----------------------------------------------------
//
// bool descargarFicheroOTA( const char* nombreFichero,
//                           uint8_t*    buffer,
//                           size_t      capacidad,
//                           size_t&     longitud
//                         )
// ----------------------------------------------------

bool descargarFicheroOTA(const char* nombreFichero,uint8_t* buffer,size_t capacidad,size_t& longitud)
{
  String           urlFichero;
  WiFiClientSecure cliente;
  HTTPClient       http;
  bool             resultado = false;

  longitud = 0;

  if ( nombreFichero == nullptr ||
       buffer        == nullptr ||
       capacidad     == 0
     )
    {
      return false;
    }

  // ----------------------------------------------------
  // 1. Comprobar conexion WiFi y reloj TLS
  // ----------------------------------------------------

  if (WiFi.status() != WL_CONNECTED)
     {
       #ifdef DEBUG
       Serial.println("OTA: ERROR WiFi desconectado");
       #endif
       return false;
     }

  if ( !sincronizarHoraTLS() )
     {
       #ifdef DEBUG
       Serial.println("OTA: ERROR reloj TLS no sincronizado");
       #endif
       return false;
     }

  // ----------------------------------------------------
  // 2. Construir URL del fichero
  // ----------------------------------------------------

  urlFichero  = String("https://");
  urlFichero += SERVIDOR_ACTUALIZACIONES_DNS;
  urlFichero += ":";
  urlFichero += SERVIDOR_ACTUALIZACIONES_PUERTO;
  urlFichero += "/";
  urlFichero += SERVIDOR_CARPETA_FIRMWARE;
  urlFichero += "/";
  urlFichero += nombreFichero;

  #ifdef DEBUG
  Serial.printf("\nOTA: Descargando: %s\n",urlFichero.c_str());
  #endif

  // ----------------------------------------------------
  // 3. Configurar HTTPS y autenticacion HTTP Basic
  // ----------------------------------------------------

  cliente.setCACert(OTA_CA_CERT);
  cliente.setTimeout(TIMEOUT_HTTP);

  http.setTimeout(TIMEOUT_HTTP);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

  if ( !http.begin(cliente, urlFichero) )
     {
       #ifdef DEBUG
       Serial.println("OTA: ERROR iniciando HTTPS");
       #endif
       return false;
     }

  enviarUsuario(&http);

  // ----------------------------------------------------
  // 4. Descargar fichero mediante GET
  // ----------------------------------------------------

  int codigoHTTP = http.GET();

  if ( codigoHTTP != HTTP_CODE_OK )
     {
       #ifdef DEBUG
       Serial.printf("OTA: ERROR GET %s: HTTP %d\n",nombreFichero,codigoHTTP);
       #endif
     }
  else
     {
       // --------------------------------------------------
       // 5. Comprobar el tamaño anunciado por el servidor
       // --------------------------------------------------

       int tamano = http.getSize();

       if (tamano <= 0 || (size_t)tamano > capacidad)
          {
            #ifdef DEBUG
            Serial.printf("OTA: ERROR tamaño no valido (%d bytes)\n",tamano);
            #endif
          }
       else
          {
            // ------------------------------------------------
            // 6. Leer los bytes exactos del fichero
            // ------------------------------------------------

            WiFiClient* flujo = http.getStreamPtr();

            if (flujo != nullptr)
               {
                flujo->setTimeout(TIMEOUT_HTTP);

                size_t recibidos = flujo->readBytes((char*)buffer,(size_t)tamano);

                if ( recibidos==(size_t)tamano )
                   {
                     longitud = recibidos;
                     resultado = true;

                     #ifdef DEBUG
                     Serial.printf("OTA: Descarga correcta: %u bytes\n",(unsigned int)longitud );
                     #endif
                   }
                else
                   {
                     #ifdef DEBUG
                     Serial.printf("OTA: ERROR descarga incompleta (%u/%d)\n",(unsigned int)recibidos,tamano);
                     #endif
                   }
               }
           }
      }

  // ----------------------------------------------------
  // 7. Cerrar conexion HTTPS
  // ----------------------------------------------------

  http.end();

  return resultado;
}



// ----------------------------------------------------
//
// bool descargarManifiestoOTA(
//    uint8_t* manifiesto,
//    size_t capacidad,
//    size_t& longitud)
//
// ----------------------------------------------------
bool descargarManifiestoOTA(uint8_t* manifiesto,size_t capacidad,size_t& longitud)
{
  #ifdef DEBUG
  Serial.println("\nOTA: Descargando ");
  Serial.print(IDE_FICHERO_FIRMWARE_JSON);
  Serial.print("...");
  #endif

  if ( capacidad > OTA_MANIFIESTO_MAX_BYTES )
     {
       capacidad = OTA_MANIFIESTO_MAX_BYTES;
     }

  bool resultado = descargarFicheroOTA(IDE_FICHERO_FIRMWARE_JSON,manifiesto,capacidad,longitud );

  #ifdef DEBUG
  if ( resultado )
     {
       Serial.println("OTA: Manifiesto descargado correctamente");
     }
  else
     {
       Serial.println("OTA: ERROR descargando manifiesto");
     }
  #endif

  return resultado;
}



// ----------------------------------------------------
//
// bool descargarFirmaOTA(
//    uint8_t* firma,
//    size_t capacidad,
//    size_t& longitud)
//
// ----------------------------------------------------
bool descargarFirmaOTA(uint8_t* firma,size_t capacidad,size_t& longitud)
{
  #ifdef DEBUG
  Serial.println("\nOTA: Descargando ");
  Serial.print(IDE_FICHERO_FIRMWARE_SIG);
  Serial.print("...");
  #endif

  if ( capacidad > OTA_FIRMA_MAX_BYTES )
     {
       capacidad = OTA_FIRMA_MAX_BYTES;
     }

  bool resultado = descargarFicheroOTA(IDE_FICHERO_FIRMWARE_SIG,firma,capacidad,longitud);

  #ifdef DEBUG
  if ( resultado )
     {
       Serial.println("OTA: Firma descargada correctamente");
     }
  else
     { 
       Serial.println("OTA: ERROR descargando firma");
     }
  #endif

  return resultado;
}



// ----------------------------------------------------
//
// void probarFirmaOTA(void)
//
// ----------------------------------------------------
void probarFirmaOTA(void)
{
  size_t           longitudManifiesto = 0;
  size_t           longitudFirma      = 0;
  DatosFirmwareOTA datos;
  
  // ----------------------------------------------------
  // Buffers estaticos para evitar desbordar loopTask
  // ----------------------------------------------------
  static uint8_t manifiesto[OTA_MANIFIESTO_MAX_BYTES];
  static uint8_t firma     [OTA_FIRMA_MAX_BYTES];
  
  Serial.println();
  Serial.println("=== PRUEBA FIRMA DIGITAL OTA ===");

  // ----------------------------------------------------
  // 1. Descargar manifiesto
  // ----------------------------------------------------

  if ( !descargarManifiestoOTA(manifiesto,sizeof(manifiesto),longitudManifiesto) )
     {
       Serial.println("PRUEBA OTA: ERROR manifiesto");
       return;
     }

  // ----------------------------------------------------
  // 2. Descargar firma
  // ----------------------------------------------------

  if ( !descargarFirmaOTA(firma,sizeof(firma),longitudFirma) )
     {
       Serial.println("PRUEBA OTA: ERROR firma");
       return;
     }

  // ----------------------------------------------------
  // 3. Verificar firma digital
  // ----------------------------------------------------

  if ( !verificarFirmaManifiesto(manifiesto,longitudManifiesto,firma,longitudFirma) )
     {
       Serial.println("PRUEBA OTA: FIRMA DIGITAL INVALIDA");
       return;
     }

  Serial.println("PRUEBA OTA: FIRMA DIGITAL CORRECTA");

  // ----------------------------------------------------
  // 4. Extraer los datos del manifiesto firmado
  // ----------------------------------------------------

  if ( !extraerDatosManifiestoOTA(manifiesto,longitudManifiesto,datos) )
     {
       Serial.println("PRUEBA OTA: ERROR formato manifiesto");
       return;
     }

  // ----------------------------------------------------
  // 5. Mostrar los datos obtenidos
  // ----------------------------------------------------

  Serial.println();
  Serial.println("=== DATOS DEL FIRMWARE FIRMADO ===");

  Serial.printf("Version: %s\n",datos.version.c_str());
  Serial.printf("Tamaño: %lu bytes\n",(unsigned long)datos.size );
  Serial.print("SHA-256: ");

  for ( size_t i = 0; i < sizeof(datos.sha256); i++ )
      {
        Serial.printf("%02x", datos.sha256[i]);
      }

  Serial.println();
  Serial.println("PRUEBA OTA: MANIFIESTO VALIDADO CORRECTAMENTE");
}



// ----------------------------------------------------
//
// bool extraerDatosManifiestoOTA( const uint8_t*    manifiesto,
//                                 size_t            longitud  ,
//                                 DatosFirmwareOTA& datos 
//                               )
//
// ----------------------------------------------------
bool extraerDatosManifiestoOTA(const uint8_t* manifiesto,size_t longitud,DatosFirmwareOTA& datos)
{
  // ----------------------------------------------------
  // 1. Comprobar parametros
  // ----------------------------------------------------

  if ( manifiesto == nullptr || longitud==0 || longitud > OTA_MANIFIESTO_MAX_BYTES )
     {
       return false;
     }

  // ----------------------------------------------------
  // 2. Convertir los bytes recibidos a String
  //    Solo despues de verificar la firma digital
  // ----------------------------------------------------

  String contenido;

  if ( !contenido.reserve(longitud + 1) )
     {
       return false;
     }

  for ( size_t i = 0; i < longitud; i++ )
      {
        if ( manifiesto[i] < 32 || manifiesto[i] > 126 )
           {
             // Se permite exclusivamente el salto de linea
             // final generado por nuestro script Python.
             if ( !(i == longitud - 1 && manifiesto[i] == '\n') )
                {
                  return false;
                }
           }
        contenido += (char)manifiesto[i];
      }

  // ----------------------------------------------------
  // 3. Verificar esquema y formato del manifiesto
  // ----------------------------------------------------

  const String prefijo =
        "{\"schema\":\"nano-esp32-ota-manifest-v1\","
         "\"sha256\":\"";

  if ( !contenido.startsWith(prefijo) )
     {
       return false;
     }

  // ----------------------------------------------------
  // 4. Extraer SHA-256 (64 caracteres hexadecimales)
  // ----------------------------------------------------

  size_t inicioHash = prefijo.length();
  size_t finHash    = inicioHash + 64;

  if ( contenido.length() < finHash )
     {
       return false;
     }

  String hashTexto = contenido.substring(inicioHash,finHash );

  for ( size_t i = 0; i < 64; i++ )
      {
        char c = hashTexto[i];

        if ( !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) )
           {
             return false;
           }
      }

  // ----------------------------------------------------
  // 5. Localizar el campo size
  // ----------------------------------------------------

  const String separadorSize = "\",\"size\":";

  if ( contenido.substring(finHash,finHash + separadorSize.length()) != separadorSize )
     {
       return false;
     }

  size_t inicioSize = finHash + separadorSize.length();

  // ----------------------------------------------------
  // 6. Localizar el campo version
  // ----------------------------------------------------

  const String separadorVersion = ",\"version\":\"";

  int posicionVersion = contenido.indexOf(separadorVersion,inicioSize);

  if ( posicionVersion < 0 )
     {
       return false;
     }

  // ----------------------------------------------------
  // 7. Validar tamaño del firmware
  // ----------------------------------------------------

  if ( (size_t)posicionVersion == inicioSize )
     {
       return false;
     }

  uint32_t tamano = 0;

  for ( size_t i = inicioSize; i < (size_t)posicionVersion; i++ )
      {
        char c = contenido[i];

        if ( c < '0' || c > '9' )
           {
             return false;
           }

        uint32_t digito = c - '0';

        // Evitar desbordamiento de uint32_t
        if ( tamano > (UINT32_MAX - digito) / 10 )
           {
             return false;
           }

        tamano = tamano * 10 + digito;
      }

  if ( tamano == 0 )
     {
       return false;
     }

  // ----------------------------------------------------
  // 8. Extraer y validar versión
  // ----------------------------------------------------

  size_t inicioVersion = (size_t)posicionVersion + separadorVersion.length();

  const String cierre = "\"}\n";

  if ( !contenido.endsWith(cierre) )
     {
       return false;
     }

  size_t finVersion = contenido.length() - cierre.length();

  if ( finVersion <= inicioVersion || finVersion - inicioVersion > 32 )
     {
       return false;
     }

  String version = contenido.substring(inicioVersion,finVersion );

  // Formato de version: numeros separados por puntos
  // Ejemplo: 1.0.2

  bool puntoAnterior = true;

  for (size_t i = 0; i < version.length(); i++)
  {
    char c = version[i];

    if (c == '.')
      {
        if (puntoAnterior)
           {
             return false;
           }

        puntoAnterior = true;
      }
    else if (c >= '0' && c <= '9')
      {
        puntoAnterior = false;
      }
    else
      {
        return false;
      }
  }

  if ( puntoAnterior )
    {
      return false;
    }

  // ----------------------------------------------------
  // 9. Convertir SHA-256 hexadecimal a 32 bytes
  // ----------------------------------------------------

  uint8_t hashBinario[32];

  for (size_t i = 0; i < 32; i++)
     {
       char alto = hashTexto[i * 2];
       char bajo = hashTexto[i * 2 + 1];

       uint8_t valorAlto = (alto <= '9') ? alto - '0' : alto - 'a' + 10;
       uint8_t valorBajo = (bajo <= '9') ? bajo - '0' : bajo - 'a' + 10;

       hashBinario[i] = (valorAlto << 4) | valorBajo;
     }

  // ----------------------------------------------------
  // 10. Guardar los datos validados
  // ----------------------------------------------------

  datos.version = version;
  datos.size    = tamano;
  memcpy(datos.sha256, hashBinario, sizeof(hashBinario));

  #ifdef DEBUG
  Serial.println("\nOTA: Datos del manifiesto correctos");
  Serial.printf("OTA: Version publicada: %s\n",datos.version.c_str());
  Serial.printf("OTA: Tamaño firmware: %lu bytes\n",(unsigned long)datos.size);
  #endif

  return true;
}











