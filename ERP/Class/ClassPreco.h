#pragma once

#include "ClassDatabase.h"
#include "Decimal.h"

// Preco de custo, markup e preco de venda do produto. O markup e um percentual sobre o custo:
// venda = custo x (1 + markup / 100).
//
// A tabela produto_preco_historico tem uma linha para cada mudanca de um dos tres, com os valores que
// passaram a valer. A ultima linha nao excluida e sempre igual ao produto: quem muda um deles, ou inclui
// um produto, chama Registrar() na mesma transacao.
class ClassPreco
{
public:
    explicit ClassPreco(ClassDatabase& database) : database(database) {}

    static Decimal Venda(const Decimal& custo, const Decimal& markup); // com 2 casas
    static Decimal Markup(const Decimal& custo, const Decimal& venda); // com 4. Lanca ERPException se o custo for zero

    // Guarda os precos do produto, como estao no banco, se algum for diferente da ultima linha. "compra" e a
    // entrada que mudou o custo; vazia, foi no cadastro.
    void Registrar(const wxString& produto, const wxString& compra = wxEmptyString);
    // Da mais nova para a mais antiga.
    DataSet Historico(const wxString& produto) const;

private:
    ClassDatabase& database;
};
