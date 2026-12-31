#pragma once

#include "ClassDatabase.h"
#include "Decimal.h"
#include <wx/datetime.h>
#include <string>
#include <vector>

// Regras da tabela movimento_financeiro, que tem as contas a pagar e a receber e vai ter tambem o
// caixa e os bancos. data_pagto vazia e conta em aberto; preenchida, e o dia em que o dinheiro
// entrou ou saiu. Nao ha campo de situacao, e o saldo nunca e gravado. O valor que sai e negativo.
//
// As datas sao texto em ISO, como no banco.
class ClassFinanceiro
{
public:
    explicit ClassFinanceiro(ClassDatabase& database) : database(database) {}

    // A data ou, se ela cair em um fim de semana ou em um feriado, o proximo dia util.
    wxString ProximoDiaUtil(const wxString& data) const;
    // Vencimento mais antigo que ainda pode ser pago hoje sem atraso: na segunda, o de sabado.
    wxString VencimentoEmDia(void) const;

    struct Parcela
    {
        wxString vencimento;
        Decimal valor;
    };
    static const int MAXIMO_PARCELAS = 360;
    // Divide o valor em parcelas de centavos inteiros: a diferenca fica na ultima. O vencimento da
    // primeira e o informado, e o das outras, de tantos em tantos dias ou, com 0, no mesmo dia dos
    // meses seguintes. Lanca ERPException se nao der ao menos um centavo para cada.
    static std::vector<Parcela> Dividir(const Decimal& valor, const wxString& vencimento, int quantidade, int dias);
    // O titulo ja gravado passa a ser a primeira destas parcelas, e as outras sao incluidas, iguais a
    // ele em tudo mais, tambem no rateio. Os valores ja vem com o sinal. Chame dentro da transacao.
    void IncluirParcelas(const wxString& id, const std::vector<Parcela>& parcelas);

    // As outras parcelas lancadas junto com este titulo que ainda estao em aberto.
    int OutrasEmAberto(const wxString& id) const;
    void ExcluirOutrasEmAberto(const wxString& id);

    // Lancam CampoException, com este campo:
    // - a conta do plano nao pode ter outras abaixo dela;
    void ConferirPlano(const wxString& id, const std::string& campo) const;
    // - a conta corrente precisa estar ativa e servir a empresa.
    void ConferirConta(const wxString& id, const wxString& empresa, const std::string& campo) const;
    // Lanca ERPException se o titulo ja foi pago ou recebido.
    void ConferirEmAberto(const wxString& id) const;

private:
    ClassDatabase& database;

    bool DiaUtil(const wxDateTime& dia) const;
    wxString SqlUsuario(void) const;
    wxString SqlOutrasEmAberto(const wxString& id) const; // a condicao
};
