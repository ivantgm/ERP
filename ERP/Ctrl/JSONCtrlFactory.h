#pragma once

#include "JSONCtrl.h"

// Escolhe a classe de cada tipo de campo da estrutura (ver ClassEstrutura). Tipo novo entra
// aqui, com a classe dele; o PanelJson nao muda.
class JSONCtrlFactory
{
public:
    using Json = JSONCtrl::Json;

    // Se o valor nao servir para o tipo da estrutura, usa um campo de texto. O lookup, que
    // precisa das funcoes dele, quem cria e o PanelJson.
    static JSONCtrl* Criar(wxWindow* parent, const JSONCtrl::Campo& campo, const Json& valor);

    // O valor como aparece nas tabelas.
    static wxString TextoDaCelula(const Json& valor, const Json& no);
    // Se a coluna fica a direita. "so_numeros": os valores dela nos dados sao todos numeros.
    static bool ColunaNumerica(const Json& no, bool so_numeros);

    // Soma de um campo de numero em todos os itens, como aparece embaixo da tabela.
    static wxString TextoDaSoma(const Json& itens, const std::string& campo, const Json& no);
    // A mesma soma ate cada item, na ordem dada (ver NumberCtrl).
    static std::vector<wxString> TextosAcumulados(const Json& itens, const std::vector<int>& ordem, const std::string& campo,
        const Json& no);
    // Para ordenar: negativo se "a" vem antes de "b", 0 se sao iguais. Sem valor vem primeiro.
    // Numeros e datas pelo valor, e o resto pelo texto que aparece, sem acentos.
    static int Comparar(const Json& a, const Json& b, const Json& no);

    // Item ou valor novo, conforme a estrutura. "modelo" e outro item, para um Sim/Nao ficar
    // gravado do mesmo jeito.
    static Json ValorVazio(const Json& no, const Json& modelo);
};
