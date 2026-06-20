#pragma once
// ============================================================================
//  Secrets.h  -  WiFi + AWS IoT credentials for the MASTER only.
//
//  Keys, endpoint and topic are kept EXACTLY as supplied. The master is the
//  only device that talks to the cloud; slaves only see RS485.
// ============================================================================

#include <Arduino.h>

// ------------------------ device / wifi ------------------------
#define DEVICE_ID  "1"
#define THINGNAME  "funtoo_test"

static const char WIFI_SSID[]     = "Antzsystems";
static const char WIFI_PASSWORD[] = "Antzsystems@123";

// ------------------------ AWS IoT endpoint ---------------------
static const char AWS_IOT_ENDPOINT[] = "a1lqe2mak4117v-ats.iot.ap-south-1.amazonaws.com";

// ------------------------ topics -------------------------------
#define AWS_IOT_SUBSCRIBE_TOPIC "funtoo/boxing"
#define AWS_IOT_PUBLISH_TOPIC   "funtoo/boxing"

// ------------------------ certificates -------------------------
static const char AWS_CERT_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDQTCCAimgAwIBAgITBmyfz5m/jAo54vB4ikPmljZbyjANBgkqhkiG9w0BAQsF
ADA5MQswCQYDVQQGEwJVUzEPMA0GA1UEChMGQW1hem9uMRkwFwYDVQQDExBBbWF6
b24gUm9vdCBDQSAxMB4XDTE1MDUyNjAwMDAwMFoXDTM4MDExNzAwMDAwMFowOTEL
MAkGA1UEBhMCVVMxDzANBgNVBAoTBkFtYXpvbjEZMBcGA1UEAxMQQW1hem9uIFJv
b3QgQ0EgMTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALJ4gHHKeNXj
ca9HgFB0fW7Y14h29Jlo91ghYPl0hAEvrAIthtOgQ3pOsqTQNroBvo3bSMgHFzZM
9O6II8c+6zf1tRn4SWiw3te5djgdYZ6k/oI2peVKVuRF4fn9tBb6dNqcmzU5L/qw
IFAGbHrQgLKm+a/sRxmPUDgH3KKHOVj4utWp+UhnMJbulHheb4mjUcAwhmahRWa6
VOujw5H5SNz/0egwLX0tdHA114gk957EWW67c4cX8jJGKLhD+rcdqsq08p8kDi1L
93FcXmn/6pUCyziKrlA4b9v7LWIbxcceVOF34GfID5yHI9Y/QCB/IIDEgEw+OyQm
jgSubJrIqg0CAwEAAaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMC
AYYwHQYDVR0OBBYEFIQYzIU07LwMlJQuCFmcx7IQTgoIMA0GCSqGSIb3DQEBCwUA
A4IBAQCY8jdaQZChGsV2USggNiMOruYou6r4lK5IpDB/G/wkjUu0yKGX9rbxenDI
U5PMCCjjmCXPI6T53iHTfIUJrU6adTrCC2qJeHZERxhlbI1Bjjt/msv0tadQ1wUs
N+gDS63pYaACbvXy8MWy7Vu33PqUXHeeE6V/Uq2V8viTO96LXFvKWlJbYK8U90vv
o/ufQJVtMVT8QtPHRh8jrdkPSHCa2XV4cdFyQzR1bldZwgJcJmApzyMZFo6IQ6XU
5MsI+yMRQ+hDKXJioaldXgjUkK642M4UwtBV8ob2xJNDd2ZhwLnoQdeXeGADbkpy
rqXRfboQnoZsG4q5WTP468SQvvG5
-----END CERTIFICATE-----
)EOF";

static const char AWS_CERT_CRT[] PROGMEM = R"KEY(
-----BEGIN CERTIFICATE-----
MIIDWTCCAkGgAwIBAgIUUkx3WOOtcLSVsMQ29w+iKhiPEpAwDQYJKoZIhvcNAQEL
BQAwTTFLMEkGA1UECwxCQW1hem9uIFdlYiBTZXJ2aWNlcyBPPUFtYXpvbi5jb20g
SW5jLiBMPVNlYXR0bGUgU1Q9V2FzaGluZ3RvbiBDPVVTMB4XDTI2MDIxNjA3MDcy
NloXDTQ5MTIzMTIzNTk1OVowHjEcMBoGA1UEAwwTQVdTIElvVCBDZXJ0aWZpY2F0
ZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAJ6jPfomeQlXEdbUZyOf
8KC4z0Iw8hO5nEBSo9l0QpUvtNNfyk4QyWz/HWDhwTzLxHMhMzMrJAen/arGCHAm
7kVTLgbbiHIwljcmvr9x3Ql7tmdLVCjDOfQgrcr+BvlD02piMnK00vzIMCtl7juH
t9LPBGPS6/OvyVAojUKyltuFzqAaODFLpnFc8wUrXAjWiihEqsdMN07vFymdtgqC
rZpSJhQxxWhB+Rd9pwMFsSB2qHfwz6Au+UWFti2CF1mTmzcMVyJ7AtK0h3dv77bH
OvDcGnalXOFtOIa7Ugk5kk1FejAg/WSvJsRrONvLjmuv+HSHUO5dHW1mwgcJ9aW0
QcMCAwEAAaNgMF4wHwYDVR0jBBgwFoAUt1CJqcOgBq+P6nL+6YjU9Xu2Tu4wHQYD
VR0OBBYEFAgX/1PQJyVlXvDl2eJRxKa41PItMAwGA1UdEwEB/wQCMAAwDgYDVR0P
AQH/BAQDAgeAMA0GCSqGSIb3DQEBCwUAA4IBAQCXUh5Q/1N0xRblpFXgq2ygNWnF
0D6U9OLjDPlR4v3lHVrt4DaH1jYXZnU0YdVnZHhWsQI3IiancUqi8bgZZsTt0xBo
QWibtsyHwnM3dTdFxjOisIe3E/ngtD6vH3rZN6xdSKbDVknU14uhdvu8gabDRCfG
P2HXRqvykJu8lI1P38sFM/a7znLgGXu0Mb1qRENmPZHmFhYIMED/80MHSsQn2cDX
+pYM0js4cmrcxW0lbSFKGUCeseSu7VY+kbfjubfUtV0VSoh1tOd/DICMN4AJ4Z8F
QI88fOsau/05K6aQzYFKnwbb4d2fvebSromm1njR0FwyPqf/ADCKW1t4OafY
-----END CERTIFICATE-----
)KEY";

static const char AWS_CERT_PRIVATE[] PROGMEM = R"KEY(
-----BEGIN RSA PRIVATE KEY-----
MIIEowIBAAKCAQEAnqM9+iZ5CVcR1tRnI5/woLjPQjDyE7mcQFKj2XRClS+001/K
ThDJbP8dYOHBPMvEcyEzMyskB6f9qsYIcCbuRVMuBtuIcjCWNya+v3HdCXu2Z0tU
KMM59CCtyv4G+UPTamIycrTS/MgwK2XuO4e30s8EY9Lr86/JUCiNQrKW24XOoBo4
MUumcVzzBStcCNaKKESqx0w3Tu8XKZ22CoKtmlImFDHFaEH5F32nAwWxIHaod/DP
oC75RYW2LYIXWZObNwxXInsC0rSHd2/vtsc68NwadqVc4W04hrtSCTmSTUV6MCD9
ZK8mxGs428uOa6/4dIdQ7l0dbWbCBwn1pbRBwwIDAQABAoIBAHrfoj/B0PplEJI/
zuuPFMjInPB+DOMuX1KLMBJctL3tR7h5d69j3UCpkc3aztwSUMWEL64weiXb/uVp
oluMK/5SYVI6dMNN0uxA/Ho47aZMxonXlQZFwPvQ3AxhGnG0EWtTSBQE72+Qd48F
0rMVelK0uoe/dbc4r0uBPXkt7x90mrD7ntIx0z+AQsXfmUwWmUu0g2tRwhmBk9ZK
xPzSckdrOrlpqqY+itB2RAM1nVByuzf4NUJRfkYVhDSlEEtcIKZWO0w8csrDbV1P
dJXL6cqRN1KIgChqs5CMPZLZbKClPP8HkOASoHymYsu9w9yroNXW2WnFK6T6fqUq
G4v10wECgYEA0A0rIyTK1R9xR1zPWZpod7gOAeiMTta7tRMNQA9kBGSiJ3wjuSSU
KoX75cEhO1aMYTgLzeYkEMixpBtQTZv3be6JBPcVtgQHarEYQfXHeV+T51uGtQse
DgJ5vDAM83FcNUua8G4nXrOuDGFR8LEf7WcUw3b6Pj+4awOMNdIAQIMCgYEAwzK1
jREEwlhjbHI8Ckey/BC/byCBm6f1/cKxm6e/2CbnSWu+bSyBNclPDxDN6iTQAVaH
9F6tYAMg2yPuCzf8Hhnemovcuf7OjtER9n1oiNb+TEhWY5GL9MpwAwwLY40jU9v/
dbDTm3zW4FtJEqWTX8eupoR+1XwZ5uVuJv/NtcECgYBRlHhPxYOLYlLm6qubtQI1
v4Qul2M9HtJnxFqzvdU4K8WxuenAFWnL6tHFW5+ORvewv2tRh2ao9ilB8jvg0sGI
57nuqnxm7NmDqoGai6d2HlY+qBMANqXIVIwrkKPjaZYAh+7vTCI/7jDXRen9eVbN
nlfz9VlWw2GrBK8cA4Z5xQKBgQCDR96c0p5dyy6LKEVDMLerGeR2a+lfc9ZY5hGn
u2mmiXuygJlhObZpI0xduJKU8E9JJxZm/yoh0djOKdsWhn+1CvcRABHisgHgQbKQ
EgY1SktbqKcZbjEv4Nr24anjOXBSHTsxv0yCXbLyz9JUjTGSEG1hJula0Y1mIlY0
OoTywQKBgChbTdded/0jRRlxU3EISeZV6MZfAycOKsm3bqPe7uZajNXC0oOczxO+
gpPx5+gANzEu47xg6g1S02jcHkuBnlPOro246gtZjZ3b5R1eAP8Gi6apvxLNndSQ
lGsByQCxP3+aDgzFevCTD7DYGzI3V//Xby0xL9r41AQfK7cfkyrS
-----END RSA PRIVATE KEY-----
)KEY";
