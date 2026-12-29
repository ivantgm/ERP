#pragma once

#include "ClassDesenho.h"
#include <memory>
#include <string>

// Desenha o DANFE da NFC-e, modelo 65, na bobina do caixa, a partir do XML. Segue o Manual de Especificacoes Tecnicas do
// DANFE NFC-e e do QR Code, versao 6.0: as partes, a ordem delas e os textos sao os dele.
//
// Em contingencia, enquanto a Sefaz nao autoriza, saem duas vias: a do consumidor e a do estabelecimento.
class ClassDanfeNFCe
{
public:
    // "bobina" e a largura do papel, em mm: 80 ou 58. "logotipo" pode ser invalido. Lanca ERPException.
    static std::unique_ptr<ClassDesenho> Desenhar(const std::string& xml, const wxImage& logotipo, bool cancelada, int bobina);
};
