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
//! @brief   Funcionalidad: Clave publica para firmar firmware.bin
//!
//! @warning REVISADO --/--/----      
//! ----------------------------------------------------------

#ifndef NANO_ESP32_OTA_FIRMA_H
#define NANO_ESP32_OTA_FIRMA_H

const char OTA_FIRMA_CLAVE_PUBLICA[] = R"PEM(
-----BEGIN PUBLIC KEY-----
MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEX8+GylJa2EXbzqGExmRWGBbvUQeo
RGid9XPK0vp+jAlmURU4w4RhvyL49oVDc77IDs7aPxkKHNTLEEF0HfyN+w==
-----END PUBLIC KEY-----
)PEM";

#endif





