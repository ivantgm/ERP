#pragma once

#include "ClassDatabase.h"
#include "Decimal.h"
#include <nlohmann/json.hpp>
#include <vector>

// Gerador de parcelas: toda divisao de um valor em vencimentos passa por aqui. Ou por uma condicao de pagamento, ou, sem
// ela, pela quantidade de parcelas.
//
// As datas sao texto em ISO, como no banco. O valor e dividido em centavos inteiros. Sem uma condicao, a sobra fica na ultima
// parcela.
class ClassParcelas
{
public:
    using Json = nlohmann::ordered_json;

    struct Parcela
    {
        wxString vencimento;
        Decimal valor;
    };

    // Da tabela condicao_pagamento. Os dias de cada parcela contam do vencimento da anterior e, na primeira, da data
    // base: 30, 30 e 30 vencem em 30, 60 e 90 dias. A contagem diz de onde eles partem:
    // - C, corridos: da propria data;
    // - M, fora o mes: do ultimo dia do mes dela. Com 10, todas vencem no dia 10;
    // - Q, fora a quinzena: do dia 15 ou, depois dele, do ultimo dia do mes;
    // - S, fora a semana: aqui os dias sao o dia da semana, de 1 (domingo) a 7 (sabado), da semana seguinte, que
    //   comeca na segunda.
    struct Condicao
    {
        struct Prazo
        {
            int dias = 0;
            Decimal percentual; // todos zero = partes iguais
        };
        wxString nome;
        wxString tipo; // A compra e venda, C so compra, V so venda
        wxString contagem;
        // O que os centavos inteiros nao dividem: U na ultima parcela, P na primeira, D um centavo em cada, desde a primeira.
        wxString sobra;
        bool ativo = true;
        std::vector<Prazo> prazos;
    };

    static const int MAXIMO = 360; // de parcelas
    static const int MAXIMO_DIAS = 999; // de uma parcela para a outra

    // Lanca ERPException se nao houver a condicao.
    static Condicao Ler(ClassDatabase& database, const wxString& id);
    static Condicao DoRegistro(const Json& registro); // do cadastro, gravado ou nao

    // Lanca CampoException, com o campo do cadastro, se a condicao nao puder gerar as parcelas.
    static void Conferir(const Condicao& condicao);

    // Lancam ERPException se nao der ao menos um centavo para cada parcela.
    static std::vector<Parcela> Gerar(const Decimal& valor, const wxString& base, const Condicao& condicao);
    // O vencimento da primeira e o informado, e o das outras, de tantos em tantos dias ou, com 0, no mesmo dia dos
    // meses seguintes.
    static std::vector<Parcela> Dividir(const Decimal& valor, const wxString& vencimento, int quantidade, int dias);

    static int DiasEntre(const wxString& de, const wxString& ate);
    // Dias da data base ate os vencimentos, em media, com o peso do valor de cada parcela.
    static Decimal PrazoMedio(const std::vector<Parcela>& parcelas, const wxString& base);
};
