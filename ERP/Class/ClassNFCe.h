#pragma once

#include "ClassCadastro.h"
#include "ClassCertificado.h"
#include <string>

// O que a NFC-e, modelo 65, tem de diferente da NF-e: o que ela nao aceita e o QR Code. Quem monta o XML e a ClassNFe, e
// quem emite, a ClassEmissorNFe.
class ClassNFCe
{
public:
    using Json = ClassCadastro::Json;

    // O que a Sefaz recusaria, com o que fazer em cada caso. "contingencia" e a data e hora da nota que ja foi entregue sem
    // a Sefaz, ou vazio. Lanca ERPException.
    static void Conferir(ClassDatabase& database, const Json& nota, const wxString& contingencia);

    // Ate quando a emitida sem a Sefaz, em "contingencia", precisa ser transmitida: 24 horas depois em alguns estados, e o fim
    // do primeiro dia util seguinte nos outros. As duas sao na hora do estado.
    static wxDateTime Prazo(const wxString& uf, const wxString& contingencia);
    static wxString PrazoNaTela(const wxDateTime& prazo); // com a hora, se nao for o dia todo

    // O elemento infNFeSupl, que vai entre o infNFe e a assinatura: o QR Code e o endereco da consulta pela chave.
    //
    // E a versao 3 do QR Code, que todos os estados aceitam e nao usa o CSC, o codigo que cada empresa pedia a Sefaz. Em
    // contingencia, ele tem os dados principais da nota, assinados com o certificado da empresa.
    static std::string Suplemento(const std::string& info, const wxString& uf, const ClassCertificado& certificado);
};
