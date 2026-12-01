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
//! @brief   Funcionalidad:  Certificado ca.crt
//!
//! @warning REVISADO --/--/----      
//! ----------------------------------------------------------

#ifndef OTA_CA_H
#define OTA_CA_H

const char OTA_CA_CERT[] = R"PEM(
-----BEGIN CERTIFICATE-----
MIIDNDCCAhygAwIBAgIURQ0Vnj2xc0W88mv/5PzqeJNAJcAwDQYJKoZIhvcNAQEL
BQAwIDEeMBwGA1UEAwwVTmFub0VTUDMyIE9UQSBSb290IENBMB4XDTI2MTEyMTA5
NTkxMVoXDTM2MTExOTA5NTkxMVowIDEeMBwGA1UEAwwVTmFub0VTUDMyIE9UQSBS
b290IENBMIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAo/6zHaprPTEK
9ZyCcvqMmg/f58OHiJPno4rNhvW2Q8kEllWcRYw1myNYTn5bf9edciuIZhkgUpuq
QD4FTINrIcc4hIgqp44mQJJ01fE0lNjZCX7jbOUfDUiNTbwyTfgBk3GqII6HZCCT
+hzsDd1y9Xg9g3fyhvxsV3KDnwl154Ovak6KjyOEE6w2xBePzcjNmXvHewO+VQFd
7EuCIdXZSrODZsnOVKgImi8TN7+7u8p2RbyOtyVd59XvWGxMGcbyOBXWvZ+fEnDE
gqMDugfn1tTej56/FQA/u5jugxBFOokgG2OSfhePfOpeGU5fP2OYlfXz63RwFZhL
yRNmcXmZpQIDAQABo2YwZDASBgNVHRMBAf8ECDAGAQH/AgEAMB0GA1UdDgQWBBQC
vlNidWzUG18+4ceGEr7dWfzaeTAfBgNVHSMEGDAWgBQCvlNidWzUG18+4ceGEr7d
WfzaeTAOBgNVHQ8BAf8EBAMCAQYwDQYJKoZIhvcNAQELBQADggEBAJ2/L4/q7+xD
aY1gITemyPCiNUjesa35neNp37TMXkGqrfYzdkIuPAZhYhnVhMX/AjbXrHW6AEtj
HikG99zm/8C6bKQ3k5+NTuZJz8Mbyp4ogVqOF3VU6SsNkBULvhcNDTJrawFlpLyC
15OPwyxSKURPj0ifbosNNOh+8nqr9bHzbeXcb6slSt1vorH8vIk7uHbRunyotcfu
Uqhdb5DOM8P26Zr7v2rxcc/0N6u1C26ikwOSmP0pMvUxnqWW+4HCopFAANsWBTcz
7xD8iOjlbxg6xsrfmu4eSrrfgy6DeSHw1oibj1/O8NkrCLJwaucoC1+zAHUI/2JZ
TelX6+c6brA=
-----END CERTIFICATE-----
)PEM";



#endif
