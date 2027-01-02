#pragma once

#include "ClassCadastro.h"
#include "Decimal.h"
#include <optional>
#include <utility>
#include <vector>

// Digitacao das quantidades do pedido de compra pela grade de uma familia de produtos, como cor e tamanho. Cada quantidade
// vira um item do pedido. O produto que ja esta nele aparece com a quantidade de agora, e mudar nela muda o item.
//
// So entram os produtos que existem e estao ativos, ou que ja estao no pedido. Kit e composto nao se compram.
// So muda o JSON do pedido, e quem grava e a tela dele.
class ClassGradePedido
{
public:
    using Json = ClassCadastro::Json;

    explicit ClassGradePedido(ClassDatabase& database) : database(database) {}

    struct Opcao
    {
        wxString nome;
        std::vector<wxString> valores;
    };
    struct Produto
    {
        wxString id;
        wxString sku;
        wxString nome;
        std::vector<size_t> valores; // um de cada opcao, pela posicao nela
    };
    struct Familia
    {
        wxString nome;
        std::vector<Opcao> opcoes; // de 1 a 3
        std::vector<Produto> produtos; // na ordem dos valores
        std::vector<wxString> fora; // SKU dos que tem os mesmos valores de outro que esta em "produtos"
    };
    // Lanca ERPException se a familia nao tiver opcoes ou produtos.
    Familia Ler(const wxString& familia, const Json& pedido) const;
    // As dos produtos que ja estao no pedido: id e nome.
    std::vector<std::pair<wxString, wxString>> Familias(const Json& pedido) const;
    wxString FamiliaDoProduto(const wxString& produto) const; // id, ou vazio

    struct NoPedido
    {
        int itens = 0;
        Decimal quantidade;
        Decimal usada; // recebida mais cancelada
        bool entregas = false; // programadas
    };
    static NoPedido Procurar(const Json& pedido, const wxString& produto);
    // Lanca ERPException se a grade nao puder por esta quantidade. Zero tira o item do pedido.
    static void ConferirQuantidade(const NoPedido& atual, const Decimal& quantidade);

    // O item com o codigo, a unidade e o fator do fornecedor, sem a quantidade e o valor.
    Json NovoItem(const ClassCadastro& cadastro, const Json& pedido, const wxString& produto) const;
    // O que ja esta no pedido ou, sem ele, um novo. Com os ultimos precos.
    Json LerItem(const ClassCadastro& cadastro, const Json& pedido, const wxString& produto) const;
    struct Mudanca
    {
        wxString produto;
        Decimal quantidade;
    };
    // O valor unitario vai para os itens novos, e para os que ainda estao sem valor.
    void Aplicar(const ClassCadastro& cadastro, Json& pedido, const std::vector<Mudanca>& mudancas, const std::optional<Decimal>& valor) const;

private:
    ClassDatabase& database;
};
