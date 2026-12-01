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
//!
//! @version Versión de SW 1.0
//! @version Versión de IDE Arduino: 2.3.10
//!
//! @brief   
//!          
//!          
//!
//! ----------------------------------------------------------

//! ----------------------------------------------------------
//!
//! @brief   Funcionalidad:  Funciones de manejo WIFI
//!
//! @warning REVISADO --/--/----      
//! ----------------------------------------------------------

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <esp_netif.h>
#include "Nano_ESP32_OTA.h"









// ----------------------------------------------------
//
// int cnx_WIFI(void)
// Retorna:
//  WIFI_CONECTADO 
//  WIFI_ERROR     
//
// ----------------------------------------------------
int cnx_WIFI(void)
{
  int resultado;
  int timeoutCnx;

  resultado  = WIFI_ERROR;
  timeoutCnx = 0;

  WiFi.mode(WIFI_STA);
  WiFi.begin(IDE_WIFI_SSID,IDE_WIFI_PASSWORD);

  while ( true )
        {
          esp_task_wdt_reset();

          if ( WiFi.status()==WL_CONNECTED )
             {
               resultado = WIFI_CONECTADO;
     
               configurarDNS_OTA(); // Configurar nuestro servidor DNS
               probarDNS_OTA();     // Comprobar resolucion del nombre DNS
     
               probarConexionTCP(); // Pruebas de conexion existentes
               probarConexionTLS();

               break;
             }
          else
             {
               espera(PAUSA_GENERAL);
               timeoutCnx++;

               if ( timeoutCnx > TIMEOUT_CNX_WIFI )
                  {
                    resultado = WIFI_ERROR;

                    #ifdef DEBUG 
                    Serial.println("Error conexion WIFI...");
                    #endif
                    break;  
                  }
             }
        }

  return(resultado);
}


// ----------------------------------------------------
//
// int enviarUsuario(HTTPClient* ptrHttp)
//
// ----------------------------------------------------
int enviarUsuario(HTTPClient* ptrHttp)
{
  int resultado;

  resultado = false;
  
  if ( ptrHttp!=nullptr )
     {
       ptrHttp->setAuthorization(OTA_USUARIO, OTA_CLAVE);
       resultado = true;
     }

  return( resultado) ;   
}



// ----------------------------------------------------
//
// void configurarDNS_OTA()
//
// ----------------------------------------------------
bool configurarDNS_OTA(void)
{
  int resultado;

   
  resultado = false;
  esp_netif_t *interfaz = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"); // Obtener la interfaz WIFI del ESP32 

  if ( interfaz!=nullptr )
     {
       
       IPAddress ipDNS = SERVIDOR_ACTUALIZACIONES_IP; // Configurar el DNS local

       esp_netif_dns_info_t dns = {};

       dns.ip.type            = IPADDR_TYPE_V4;
       dns.ip.u_addr.ip4.addr = (uint32_t)ipDNS;

       esp_err_t test = esp_netif_set_dns_info( interfaz,ESP_NETIF_DNS_MAIN, &dns );

       if ( test!=ESP_OK )
         {
            Serial.printf("ERROR configurando DNS: %d\n", (int)test );
            resultado = false;
         }
      else
         {
           Serial.print("DNS configurado: ");
           Serial.println(WiFi.dnsIP());
           resultado = true;
         }
     }
  else
     {
       Serial.println("ERROR: interfaz WIFI no encontrada");
     }

  return( resultado );
}



// ----------------------------------------------------
//
// void probarDNS_OTA(void)
//
// ----------------------------------------------------
void probarDNS_OTA(void)
{
  IPAddress ipServidor;

  Serial.println("Probando DNS OTA...");

  if ( WiFi.hostByName(SERVIDOR_ACTUALIZACIONES_DNS, ipServidor) )
     {
       Serial.print("DNS OTA: ");
       Serial.println(ipServidor);
     }
  else
     {
       Serial.print("ERROR resolviendo ");
       Serial.println(SERVIDOR_ACTUALIZACIONES_DNS);
     }
}



// ----------------------------------------------------
//
// void probarConexionTCP(void)
//
// ----------------------------------------------------
void probarConexionTCP(void)
{
  WiFiClient cliente;

  IPAddress ipServidor = SERVIDOR_ACTUALIZACIONES_IP; // Configurar el DNS local
  
  Serial.println();
  Serial.println("=== PRUEBA TCP ===");

  Serial.printf("Conectando a %s:%d\n",SERVIDOR_ACTUALIZACIONES_IP.toString().c_str(),SERVIDOR_ACTUALIZACIONES_PUERTO);
  
  if ( cliente.connect(ipServidor, SERVIDOR_ACTUALIZACIONES_PUERTO) ) { Serial.println("TCP: Conexion correcta"); }
  else                                                                { Serial.println("TCP: ERROR de conexion"); }

  cliente.stop();
}



// ----------------------------------------------------
//
// void probarConexionTLS(void)
//
// ----------------------------------------------------
void probarConexionTLS(void)
{
  WiFiClientSecure cliente;

  Serial.println();
  Serial.println("=== PRUEBA TLS ===");

  if ( !sincronizarHoraTLS() )
     {
       Serial.println("TLS: Reloj no disponible");
     }
  else
     {
       time_t ahora = time(nullptr);

       Serial.printf("TLS: Timestamp actual = %lld\n",(long long)ahora);

       struct tm fechaUTC;
       gmtime_r(&ahora, &fechaUTC);

       Serial.printf("TLS: Fecha UTC = %04d-%02d-%02d %02d:%02d:%02d\n",
                     fechaUTC.tm_year + 1900,
                     fechaUTC.tm_mon  + 1   ,
                     fechaUTC.tm_mday       ,
                     fechaUTC.tm_hour       ,
                     fechaUTC.tm_min        ,
                     fechaUTC.tm_sec
                    );

    
       cliente.setCACert(OTA_CA_CERT); // Certificado de nuestra CA privada
       cliente.setTimeout(10);

       Serial.printf("TLS: Conectando a %s:%d\n",SERVIDOR_ACTUALIZACIONES_DNS,SERVIDOR_ACTUALIZACIONES_PUERTO);

       if ( cliente.connect(SERVIDOR_ACTUALIZACIONES_DNS, SERVIDOR_ACTUALIZACIONES_PUERTO) )
          {
            Serial.println("TLS: Conexion segura correcta");
          }
       else
          {
            Serial.println("TLS: ERROR estableciendo conexion");

            char mensaje[160] = {0};

            int error = cliente.lastError(mensaje,sizeof(mensaje) );

            Serial.printf("TLS: Codigo error = %d\n",error );
            Serial.printf("TLS: Detalle = %s\n",mensaje );
          }

       cliente.stop();

    }
}





