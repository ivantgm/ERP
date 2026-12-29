#pragma once

#include "ClassDesenho.h"
#include <memory>
#include <string>

// Desenha o que se imprime de uma NF-e, a partir do XML: o DANFE do modelo 55, em retrato, e a carta de correcao ou o
// cancelamento. O da NFC-e, em bobina, e o da ClassDanfeNFCe.
//
// O DANFE segue a NT 2026.010 (versao 1.10), da reforma tributaria. Com o IBS, a CBS e o Seletivo cobrados por fora, os
// precos impressos ja vem com eles, e por isso sao diferentes dos do XML. So aparece o que o XML tem.
class ClassDanfe
{
public:
    // "xml" e o da nota, com o protocolo ou so assinada. "logotipo" pode ser invalido. "bobina" e a largura do papel da
    // NFC-e, em mm. Lanca ERPException.
    static std::unique_ptr<ClassDesenho> Desenhar(const std::string& xml, const wxImage& logotipo, bool cancelada, int bobina = 80);

    // "1234.5" vira "1.234,50", como no Brasil, em qualquer Windows.
    static wxString Valor(const wxString& numero);

    // "evento" e o XML dele, com o protocolo (procEventoNFe).
    static std::unique_ptr<ClassDesenho> DesenharEvento(const std::string& xml, const std::string& evento);
};
