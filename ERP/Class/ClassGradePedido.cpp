#include "ClassGradePedido.h"
#include "ClassCompra.h"
#include "ClassPedidoCompra.h"
#include "Util.h"
#include <algorithm>
#include <map>
#include <set>

using Json = ClassGradePedido::Json;
using Caminho = Json::json_pointer;

static const int CASAS_QUANTIDADE = 4;

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

static wxString Mostrar(const Decimal& quantidade)
{
    return FormatarNumero(quantidade.Texto(0), 0);
}

// Os ids dos produtos do pedido, para um IN do SQL. Nunca vazio.
static wxString ProdutosDoPedido(ClassDatabase& database, const Json& pedido)
{
    wxString ids = "0";
    for (const Json& item : pedido.at("itens")) {
        const wxString produto = Texto(item, "/produto/id");
        ids += produto.empty() ? wxString() : ", " + database.Escapar(produto);
    }
    return ids;
}

// Os numeros em ordem, como 38, 40 e 42. Os outros valores ficam na ordem em que os produtos foram criados.
static void Ordenar(std::vector<wxString>& valores)
{
    Decimal numero;
    if (std::all_of(valores.begin(), valores.end(), [&](const wxString& valor) { return Decimal::Ler(valor, numero); })) {
        std::stable_sort(valores.begin(), valores.end(), [](const wxString& um, const wxString& outro) {
            Decimal a, b;
            Decimal::Ler(um, a);
            Decimal::Ler(outro, b);
            return a < b;
        });
    }
}

ClassGradePedido::Familia ClassGradePedido::Ler(const wxString& familia, const Json& pedido) const
{
    const wxString id = database.Escapar(familia);
    const DataSet dados = database.Execute("SELECT nome, opcao_1, opcao_2, opcao_3 FROM produto_familia WHERE id = " + id);
    if (dados.linhas.empty()) {
        throw ERPException(L"Esta família não existe mais.");
    }
    Familia lida;
    lida.nome = dados.linhas[0][0];
    for (size_t i = 1; i < 4; i++) {
        const wxString opcao = dados.linhas[0][i].Strip(wxString::both);
        if (!opcao.empty()) {
            lida.opcoes.push_back({ opcao, {} });
        }
    }
    if (lida.opcoes.empty()) {
        throw ERPException(wxString::Format(L"A família \"%s\" não tem nenhuma opção, como Cor ou Tamanho. Preencha no cadastro dela.", lida.nome));
    }

    std::map<wxString, std::map<wxString, wxString>> atributos; // de cada produto
    for (const auto& linha : database.Execute("SELECT a.id_produto, a.nome, a.valor, a.unidade FROM produto_atributo a JOIN produto p ON p.id = a.id_produto "
            "WHERE a.u_delete IS NULL AND p.id_familia = " + id + " ORDER BY a.id").linhas) {
        atributos[linha[0]][SemAcentos(linha[1])] = (linha[2] + " " + linha[3]).Strip(wxString::both);
    }
    std::vector<std::pair<Produto, std::vector<wxString>>> produtos; // com os valores
    for (const auto& linha : database.Execute("SELECT id, sku, nome FROM produto WHERE id_familia = " + id + " AND tipo NOT IN ('K', 'C') AND ((u_delete IS NULL AND ativo = 1) "
            "OR id IN (" + ProdutosDoPedido(database, pedido) + ")) ORDER BY id").linhas) {
        std::vector<wxString> valores;
        for (Opcao& opcao : lida.opcoes) {
            valores.push_back(atributos[linha[0]][SemAcentos(opcao.nome)]);
            const wxString valor = SemAcentos(valores.back());
            if (!valor.empty() && std::none_of(opcao.valores.begin(), opcao.valores.end(), [&](const wxString& outro) { return SemAcentos(outro) == valor; })) {
                opcao.valores.push_back(valores.back());
            }
        }
        produtos.push_back({ { linha[0], linha[1], linha[2], {} }, valores });
    }
    if (produtos.empty()) {
        throw ERPException(wxString::Format(L"A família \"%s\" não tem nenhum produto ativo. Para criar, use o botão Gerar grade do cadastro dela.", lida.nome));
    }
    for (Opcao& opcao : lida.opcoes) {
        Ordenar(opcao.valores);
    }

    std::set<std::vector<size_t>> ocupados;
    for (auto& [produto, valores] : produtos) {
        for (size_t i = 0; i < lida.opcoes.size(); i++) {
            Opcao& opcao = lida.opcoes[i];
            const wxString nome = valores[i].empty() ? "(sem " + opcao.nome.Lower() + ")" : valores[i]; // este fica por ultimo
            const auto valor = std::find_if(opcao.valores.begin(), opcao.valores.end(), [&](const wxString& outro) { return SemAcentos(outro) == SemAcentos(nome); });
            produto.valores.push_back(valor - opcao.valores.begin());
            if (valor == opcao.valores.end()) {
                opcao.valores.push_back(nome);
            }
        }
        if (ocupados.insert(produto.valores).second) {
            lida.produtos.push_back(produto);
        }
        else {
            lida.fora.push_back(produto.sku);
        }
    }
    std::sort(lida.produtos.begin(), lida.produtos.end(), [](const Produto& um, const Produto& outro) { return um.valores < outro.valores; });
    return lida;
}

std::vector<std::pair<wxString, wxString>> ClassGradePedido::Familias(const Json& pedido) const
{
    std::vector<std::pair<wxString, wxString>> familias;
    for (const auto& linha : database.Execute("SELECT DISTINCT f.id, f.nome FROM produto p JOIN produto_familia f ON f.id = p.id_familia WHERE p.id IN (" +
            ProdutosDoPedido(database, pedido) + ") ORDER BY f.nome").linhas) {
        familias.push_back({ linha[0], linha[1] });
    }
    return familias;
}

wxString ClassGradePedido::FamiliaDoProduto(const wxString& produto) const
{
    const DataSet dados = database.Execute("SELECT id_familia FROM produto WHERE id = " + database.Escapar(produto));
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

// ---- As quantidades

ClassGradePedido::NoPedido ClassGradePedido::Procurar(const Json& pedido, const wxString& produto)
{
    NoPedido atual;
    for (const Json& item : pedido.at("itens")) {
        if (Texto(item, "/produto/id") == produto) {
            atual.itens++;
            atual.quantidade += Numero(item, "/quantidade");
            atual.usada += Numero(item, "/quantidade_recebida") + Numero(item, "/quantidade_cancelada");
            atual.entregas = atual.entregas || !item.at("entregas").empty();
        }
    }
    return atual;
}

void ClassGradePedido::ConferirQuantidade(const NoPedido& atual, const Decimal& quantidade)
{
    if (quantidade == atual.quantidade) {
        return;
    }
    if (atual.itens > 1) {
        throw ERPException(wxString::Format(L"Este produto está em %d itens do pedido. Mude a quantidade em cada um deles.", atual.itens));
    }
    if (atual.entregas) {
        throw ERPException(L"Este item tem entregas programadas. Mude a quantidade na tela do item, junto com elas.");
    }
    if (quantidade.Sinal() < 0) {
        throw ERPException(L"A quantidade não pode ser menor que zero.");
    }
    if (quantidade.Arredondar(CASAS_QUANTIDADE) != quantidade) {
        throw ERPException(wxString::Format(L"A quantidade pode ter até %d casas.", CASAS_QUANTIDADE));
    }
    if (quantidade < atual.usada) {
        throw ERPException(wxString::Format(L"A quantidade não pode ser menor que %s, que já foi recebida ou cancelada.", Mostrar(atual.usada)));
    }
}

Json ClassGradePedido::NovoItem(const ClassCadastro& cadastro, const Json& pedido, const wxString& produto) const
{
    const ClassCompra compra(database);
    const std::optional<ClassCompra::Produto> dados = compra.DadosDoProduto(produto);
    if (!dados) {
        throw ERPException(L"Este produto não existe mais.");
    }
    const ClassCompra::Ligacao ligacao = compra.DoProduto(Texto(pedido, "/fornecedor/id"), produto).value_or(ClassCompra::Ligacao{ produto, "", "", "", "" });
    Json item = cadastro.NovoItem(Caminho("/itens"));
    item["produto"] = cadastro.LerLookup(cadastro.Estrutura().at("campos").at("itens").at("campos").at("produto"), produto);
    item["codigo_fornecedor"] = ligacao.codigo.utf8_string();
    item["descricao"] = (ligacao.descricao.empty() ? dados->nome : ligacao.descricao).utf8_string();
    // Como na digitacao do item (ver FrameCadastroItensCompra::PorProduto).
    const wxString unidade = ligacao.unidade.empty() && ligacao.fator.empty() ? dados->unidade : ligacao.unidade;
    item["unidade"] = unidade.utf8_string();
    Decimal fator = 1;
    Decimal::Ler(ligacao.fator.empty() ? compra.FatorDaUnidade(produto, unidade) : ligacao.fator, fator);
    item["fator"] = (fator.Sinal() > 0 ? fator : Decimal(1)).Json();
    ClassPedidoCompra(database).CompletarItem(pedido, item);
    return item;
}

Json ClassGradePedido::LerItem(const ClassCadastro& cadastro, const Json& pedido, const wxString& produto) const
{
    for (const Json& item : pedido.at("itens")) {
        if (Texto(item, "/produto/id") == produto) {
            Json completo = item;
            ClassPedidoCompra(database).CompletarItem(pedido, completo);
            return completo;
        }
    }
    return NovoItem(cadastro, pedido, produto);
}

void ClassGradePedido::Aplicar(const ClassCadastro& cadastro, Json& pedido, const std::vector<Mudanca>& mudancas, const std::optional<Decimal>& valor) const
{
    Json novo = pedido; // se algo falhar, nada muda
    Json& itens = novo.at("itens");
    for (const Mudanca& mudanca : mudancas) {
        ConferirQuantidade(Procurar(novo, mudanca.produto), mudanca.quantidade);
        auto item = std::find_if(itens.begin(), itens.end(), [&](const Json& outro) { return Texto(outro, "/produto/id") == mudanca.produto; });
        if (mudanca.quantidade.Sinal() == 0) {
            if (item != itens.end()) {
                itens.erase(item);
            }
            continue;
        }
        if (item == itens.end()) {
            itens.push_back(NovoItem(cadastro, novo, mudanca.produto));
            item = itens.end() - 1;
        }
        (*item)["quantidade"] = mudanca.quantidade.Json();
        if (valor && Texto(*item, "/valor_unitario").empty()) {
            (*item)["valor_unitario"] = valor->Json();
        }
        if (!Texto(*item, "/valor_unitario").empty()) {
            (*item)["valor_total"] = nullptr; // e calculado de novo
        }
    }
    for (size_t i = 0; i < itens.size(); i++) {
        itens[i]["posicao"] = i + 1;
    }
    ClassPedidoCompra::Calcular(novo);
    pedido = novo;
}
