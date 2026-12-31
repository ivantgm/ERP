#pragma once

#include "ClassFinanceiro.h"
#include <map>

// Remanejamento: troca contas em aberto da mesma pessoa por outras, com novos vencimentos, e pode somar um acrescimo ou
// tirar um desconto. As antigas sao marcadas como excluidas, e a movimento_financeiro_remanejado liga cada uma a primeira
// das novas. As novas se ligam entre si como as parcelas, pelo id_primeira_parcela.
//
// Se nenhuma das novas foi paga, da para desfazer: elas sao excluidas, e as antigas voltam.
class ClassRemanejamento
{
public:
    explicit ClassRemanejamento(ClassDatabase& database) : database(database), financeiro(database) {}

    struct Antigas
    {
        std::vector<wxString> ids;
        bool pagar = true;
        wxString pessoa; // o nome
        Decimal aberto;  // a soma, positiva
        DataSet tabela;  // para a tela; a primeira coluna e o id
    };
    // Lanca ERPException se alguma foi paga ou excluida, ou se nao forem todas da mesma pessoa e da mesma empresa.
    Antigas Ler(const std::vector<wxString>& ids) const;

    struct Pedido
    {
        std::vector<wxString> ids;
        Decimal aberto; // como estava na tela, para notar se mudou
        Decimal acrescimo;
        Decimal desconto;
        wxString documento;
        wxString historico;
        std::vector<ClassFinanceiro::Parcela> parcelas; // valores positivos, com a soma de aberto + acrescimo - desconto
    };
    // Devolve o id da primeira conta nova. Lanca ERPException.
    wxString Remanejar(const Pedido& pedido);

    // Primeira das contas novas do remanejamento que criou esta. Vazia se ela nao veio de um.
    wxString Origem(const wxString& id) const;
    // As contas antigas e as novas, para a tela.
    DataSet Contas(const wxString& primeira) const;
    void Desfazer(const wxString& primeira); // lanca ERPException

private:
    ClassDatabase& database;
    ClassFinanceiro financeiro;

    using Classificacao = std::pair<wxString, wxString>; // plano de contas e centro de custo; podem ser vazios
    // Quanto das contas antigas esta em cada uma, com o rateio delas.
    std::map<Classificacao, Decimal> Classificar(const Antigas& antigas) const;
    // Em percentuais de 2 casas, como no cadastro, que somam 100.
    static std::vector<std::pair<Classificacao, Decimal>> Percentuais(const std::map<Classificacao, Decimal>& valores);
    wxString Lista(const std::vector<wxString>& ids) const; // para o IN
    wxString SqlEditado(void) const;
    wxString SqlExcluido(void) const;
    wxString SqlUsuario(void) const;
};
