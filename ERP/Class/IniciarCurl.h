#pragma once

#include "ClassException.h"
#include <curl/curl.h>

// Antes de usar a libcurl, na thread da tela, que e quem chama a Sefaz e o servidor de e-mail. A do Windows tambem vem
// com a criptografia dele, e a do ERP e a OpenSSL (ver ClassCertificado).
inline void IniciarCurl(void)
{
    static const bool iniciada = curl_global_sslset(CURLSSLBACKEND_OPENSSL, nullptr, nullptr) == CURLSSLSET_OK &&
        curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    if (!iniciada) {
        throw ERPException(L"A biblioteca de conexão (curl) não pôde ser iniciada com a OpenSSL.");
    }
}
