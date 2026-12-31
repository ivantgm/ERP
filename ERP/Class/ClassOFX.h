#pragma once

#include "Decimal.h"
#include <string>
#include <vector>

// Extrato de uma conta em um arquivo OFX, o que os bancos oferecem para baixar. As datas ficam em ISO.
struct ExtratoOFX
{
    struct Linha
    {
        wxString data;
        Decimal valor; // o que saiu e negativo
        wxString historico;
        wxString documento;
        wxString codigo; // FITID: o da linha no banco. Alguns bancos o repetem
    };
    wxString banco; // o numero dele
    wxString agencia;
    wxString conta;
    std::vector<Linha> linhas; // sem as de valor zero, que sao so avisos
    wxString data_saldo;       // vazia se o arquivo nao tem o saldo
    Decimal saldo;             // no fim desse dia
};

// Le o OFX 1, em que quase nenhuma marca e fechada, e o 2, que e um XML. Um arquivo pode ter mais de uma
// conta. Lanca ERPException se nao for um OFX, ou se uma linha tiver a data ou o valor invalido.
std::vector<ExtratoOFX> LerOFX(const std::string& conteudo);
