#include "ClassDevolucaoCompra.h"
#include "ClassCompra.h"
#include "ClassEstoque.h"
#include "ClassException.h"
#include "ClassFinanceiro.h"
#include "ClassRecebimentoPedido.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <algorithm>
#include <map>

using Json = ClassDevolucaoCompra::Json;
using Caminho = Json::json_pointer;

struct ValorDevolvido
{
    std::string nome;    // no item, e a coluna nas duas tabelas de itens
    std::string na_nota; // nos valores da devolucao
    bool diminui;
};

// O primeiro e o dos produtos. Os outros sao os mesmos da entrada de compra: ver Valores() em ClassCompra.
static const std::vector<ValorDevolvido>& Nomes(void)
{
    static const std::vector<ValorDevolvido> nomes = { { "valor_total", "v_produtos", false }, { "desconto", "v_desconto", true }, { "frete", "v_frete", false },
        { "seguro", "v_seguro", false }, { "outras", "v_outras", false }, { "v_ipi", "v_ipi", false }, { "v_st", "v_st", false },
        { "v_fcp_st", "v_fcp_st", false }, { "v_ibs", "v_ibs", false }, { "v_cbs", "v_cbs", false }, { "v_is", "v_is", false } };
    return nomes;
}

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

static Decimal DoBanco(const wxString& texto)
{
    Decimal numero;
    Decimal::Ler(texto, numero); // vazio e zero
    return numero;
}

static Json OuVazio(const Decimal& valor)
{
    return valor.Sinal() == 0 ? nlohmann::ordered_json() : valor.Json();
}

static Json NumeroDoId(const wxString& id)
{
    long long numero = 0;
    return id.ToLongLong(&numero) ? Json(numero) : Json();
}

static wxString Dinheiro(const Decimal& valor)
{
    return "R$ " + FormatarNumero(valor.Texto(2), 2);
}

static wxString Mostrar(const Decimal& quantidade)
{
    return ClassEstoque::Mostrar(quantidade.Double());
}

static wxString Dia(const wxString& iso)
{
    return DataNaTela(Json(iso.Left(10).utf8_string()));
}

static wxString Nome(const Json& item)
{
    return "\"" + Texto(item, "/produto/nome") + "\"";
}

// Em digitacao, ou com a nota autorizada e sem ter sido efetivada.
static bool Aberta(const Json& registro)
{
    const wxString situacao = Texto(registro, "/situacao");
    return situacao == "D" || situacao == "A";
}

static bool GeraFinanceiro(const Json& registro)
{
    return registro.at("financeiro").at("gera_financeiro") == true;
}

wxString ClassDevolucaoCompra::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

wxString ClassDevolucaoCompra::SqlTexto(const wxString& texto) const
{
    return texto.empty() ? wxString("NULL") : database.Escapar(texto);
}

wxString ClassDevolucaoCompra::SqlExcluido(void) const
{
    return "u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora();
}

wxString ClassDevolucaoCompra::Lista(const std::vector<wxString>& ids) const
{
    wxString lista;
    for (const wxString& id : ids) {
        lista += (lista.empty() ? "" : ", ") + database.Escapar(id);
    }
    return "(" + (lista.empty() ? wxString("NULL") : lista) + ")";
}

// ---- Os itens da compra

void ClassDevolucaoCompra::LerOrigens(const wxString& compra, const wxString& devolucao)
{
    enum { ID, COMPRA, NUMERO, PRODUTO, LOCAL, POSICAO, QUANTIDADE, CUSTO, CONTROLA, MOVIMENTOS, ENTROU, VALORES };
    wxString colunas, somas;
    for (const ValorDevolvido& valor : Nomes()) {
        colunas += ", i." + valor.nome;
        somas += ", SUM(d." + valor.nome + ")";
    }
    const wxString da_compra = " WHERE i.u_delete IS NULL AND i.id_compra = " + database.Escapar(compra);
    const DataSet dados = database.Execute("SELECT i.id, i.id_compra, c.numero, i.id_produto, COALESCE(i.id_local, c.id_local), i.posicao, i.quantidade_estoque, "
        "i.custo_unitario, CASE WHEN p.nao_controla_estoque = 1 THEN 0 ELSE 1 END, "
        "(SELECT COUNT(*) FROM produto_estoque e WHERE e.u_delete IS NULL AND e.id_compra_item = i.id), "
        "(SELECT SUM(e.quantidade) FROM produto_estoque e WHERE e.u_delete IS NULL AND e.id_compra_item = i.id)" + colunas +
        " FROM compra_item i JOIN compra c ON c.id = i.id_compra JOIN produto p ON p.id = i.id_produto" + da_compra);
    for (const auto& linha : dados.linhas) {
        Origem origem;
        origem.id = linha[ID];
        origem.compra = linha[COMPRA];
        origem.nota = linha[NUMERO];
        origem.produto = linha[PRODUTO];
        origem.local = linha[LOCAL];
        linha[POSICAO].ToLong(&origem.posicao);
        origem.quantidade = DoBanco(linha[QUANTIDADE]);
        origem.custo = linha[CUSTO];
        // O que nao controla estoque nao tem movimento, e entrou o que esta na nota.
        origem.entrou = linha[MOVIMENTOS] != "0" ? DoBanco(linha[ENTROU]).Arredondar(3) : linha[CONTROLA] == "1" ? Decimal() : origem.quantidade;
        for (size_t i = 0; i < Nomes().size(); i++) {
            origem.valores.push_back(DoBanco(linha[VALORES + i]).Arredondar(2));
            origem.devolvidos.push_back(Decimal());
        }
        origens[origem.id] = origem;
    }
    for (const auto& atendido : ClassRecebimentoPedido(database).Atendidos(compra)) {
        origens.at(atendido.first).pedidos = atendido.second.pedidos;
        origens.at(atendido.first).do_pedido = atendido.second.recebida;
    }
    for (const auto& linha : database.Execute("SELECT d.id_compra_item, SUM(d.quantidade)" + somas + " FROM devolucao_compra_item d JOIN devolucao_compra v ON "
        "v.id = d.id_devolucao_compra JOIN compra_item i ON i.id = d.id_compra_item" + da_compra + " AND d.u_delete IS NULL AND v.u_delete IS NULL AND v.situacao NOT IN ('D', 'C')" +
        (devolucao.empty() ? wxString() : " AND v.id <> " + database.Escapar(devolucao)) + " GROUP BY d.id_compra_item").linhas) {
        Origem& origem = origens.at(linha[0]);
        origem.devolvida = DoBanco(linha[1]).Arredondar(3);
        for (size_t i = 0; i < Nomes().size(); i++) {
            origem.devolvidos[i] = DoBanco(linha[2 + i]).Arredondar(2);
        }
    }
}

const ClassDevolucaoCompra::Origem& ClassDevolucaoCompra::Procurar(const Json& item) const
{
    const auto origem = origens.find(Texto(item, "/id_compra_item"));
    if (origem == origens.end()) {
        throw ERPException(wxString::Format(L"%s não está mais na compra. Exclua esta devolução e comece outra.", Nome(item)));
    }
    return origem->second;
}

std::vector<wxString> ClassDevolucaoCompra::Compras(const Json& registro) const
{
    std::vector<wxString> itens, compras;
    for (const Json& item : registro.at("itens")) {
        itens.push_back(Texto(item, "/id_compra_item"));
    }
    for (const auto& linha : database.Execute("SELECT DISTINCT id_compra FROM compra_item WHERE id IN " + Lista(itens) + " ORDER BY id_compra").linhas) {
        compras.push_back(linha[0]);
    }
    return compras;
}

// ---- O registro na tela

wxString ClassDevolucaoCompra::EmDigitacao(const wxString& compra) const
{
    const DataSet dados = database.Execute("SELECT v.id FROM devolucao_compra v JOIN devolucao_compra_item d ON d.id_devolucao_compra = v.id JOIN compra_item i ON "
        "i.id = d.id_compra_item WHERE v.u_delete IS NULL AND d.u_delete IS NULL AND v.situacao = 'D' AND i.id_compra = " + database.Escapar(compra) +
        " ORDER BY v.id DESC LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

Json ClassDevolucaoCompra::Comecar(ClassCadastro& cadastro, const wxString& compra)
{
    const DataSet dados = database.Execute("SELECT situacao, id_empresa, id_fornecedor, gera_financeiro FROM compra WHERE u_delete IS NULL AND id = " + database.Escapar(compra));
    if (dados.linhas.empty() || dados.linhas[0][0] != "E") {
        throw ERPException(L"Só dá para devolver uma compra efetivada. Enquanto ela não está, a mercadoria não entrou no estoque: altere a compra.");
    }
    Esquecer();
    Json registro = cadastro.Novo();
    cadastro.PorColuna(registro, { "id_empresa", dados.linhas[0][1] });
    cadastro.PorColuna(registro, { "id_fornecedor", dados.linhas[0][2] });
    cadastro.PorColuna(registro, { "id_plano_contas", ClassFinanceiro(database).PlanoDoAjuste("DV") });
    registro["financeiro"]["gera_financeiro"] = dados.linhas[0][3] == "1";
    IncluirItens(cadastro, registro, compra);
    return registro;
}

void ClassDevolucaoCompra::Juntar(ClassCadastro& cadastro, Json& registro, const wxString& compra)
{
    const DataSet dados = database.Execute("SELECT situacao, id_empresa, id_fornecedor FROM compra WHERE u_delete IS NULL AND id = " + database.Escapar(compra));
    if (dados.linhas.empty() || dados.linhas[0][0] != "E") {
        throw ERPException(wxString::Format(L"A compra %s não está efetivada, e não pode ser devolvida.", compra));
    }
    if (dados.linhas[0][1] != Texto(registro, "/empresa/id") || dados.linhas[0][2] != Texto(registro, "/fornecedor/id")) {
        throw ERPException(wxString::Format(L"A compra %s é de outro fornecedor ou de outra empresa. Uma devolução só junta compras do mesmo fornecedor, para a mesma empresa.", compra));
    }
    for (const Json& item : registro.at("itens")) {
        if (Texto(item, "/compra") == compra) {
            throw ERPException(wxString::Format(L"A compra %s já está nesta devolução.", compra));
        }
    }
    IncluirItens(cadastro, registro, compra);
}

void ClassDevolucaoCompra::IncluirItens(ClassCadastro& cadastro, Json& registro, const wxString& compra)
{
    LerOrigens(compra, Texto(registro, "/id"));
    std::vector<const Origem*> itens;
    for (const auto& origem : origens) {
        if (origem.second.compra == compra && origem.second.Resta().Sinal() > 0) {
            itens.push_back(&origem.second);
        }
    }
    if (itens.empty()) {
        throw ERPException(wxString::Format(L"Nada da compra %s pode ser devolvido: tudo o que entrou já voltou para o fornecedor.", compra));
    }
    std::sort(itens.begin(), itens.end(), [](const Origem* um, const Origem* outro) { return um->posicao < outro->posicao; });
    for (const Origem* origem : itens) {
        Json item = cadastro.NovoItem(Caminho("/itens"));
        Mostrar(cadastro, item, *origem);
        ListarLotes(item);
        registro["itens"].push_back(item);
    }
    CompletarParcelas(cadastro, registro);
    Calcular(registro);
}

// O que vem da compra. Em um item novo, tambem o que a pessoa pode trocar.
void ClassDevolucaoCompra::Mostrar(ClassCadastro& cadastro, Json& item, const Origem& origem) const
{
    const Json& campos = cadastro.Estrutura().at("campos").at("itens").at("campos");
    if (item.at("id_compra_item").is_null()) {
        item["id_compra_item"] = NumeroDoId(origem.id);
        item["quantidade"] = 0;
        item["local"] = cadastro.LerLookup(campos.at("local"), origem.local);
    }
    item["produto"] = cadastro.LerLookup(campos.at("produto"), origem.produto);
    item["compra"] = NumeroDoId(origem.compra);
    item["nota"] = NumeroDoId(origem.nota);
    item["pedido"] = origem.pedidos.utf8_string();
    if (origem.pedidos.empty()) {
        item["repor"] = false; // nao ha onde voltar a faltar
    }
    item["posicao"] = origem.posicao;
    item["quantidade_comprada"] = origem.entrou.Json();
    item["devolvida"] = OuVazio(origem.devolvida);
}

void ClassDevolucaoCompra::Completar(ClassCadastro& cadastro, Json& registro)
{
    const wxString id = Texto(registro, "/id");
    const bool aberta = Aberta(registro);
    Json& itens = registro.at("itens");
    registro["nota"] = NomeDaNota(registro).utf8_string();
    Esquecer();
    for (const wxString& compra : Compras(registro)) {
        LerOrigens(compra, id);
    }
    std::vector<wxString> presentes;
    for (Json& item : itens) {
        const auto origem = origens.find(Texto(item, "/id_compra_item"));
        presentes.push_back(Texto(item, "/id_compra_item"));
        if (origem == origens.end()) {
            continue; // a compra foi estornada e mudada: so aparece, e nao da mais para efetivar
        }
        Mostrar(cadastro, item, origem->second);
        if (aberta) {
            const Json gravados = item.at("lotes");
            ListarLotes(item);
            for (const Json& gravado : gravados) { // um que ficou sem saldo continua, para a pessoa ver
                Json& lotes = item.at("lotes");
                const auto lote = std::find_if(lotes.begin(), lotes.end(), [&](const Json& outro) { return outro.at("id_lote") == gravado.at("id_lote"); });
                if (lote != lotes.end()) {
                    (*lote)["quantidade"] = gravado.at("quantidade");
                }
                else {
                    lotes.push_back(gravado);
                    lotes.back()["saldo"] = 0;
                }
            }
        }
    }
    if (Texto(registro, "/situacao") == "D") {
        for (const auto& origem : origens) {
            if (origem.second.Resta().Sinal() > 0 && std::find(presentes.begin(), presentes.end(), origem.first) == presentes.end()) {
                Json item = cadastro.NovoItem(Caminho("/itens"));
                Mostrar(cadastro, item, origem.second);
                ListarLotes(item);
                itens.push_back(item);
            }
        }
    }
    CompletarParcelas(cadastro, registro);
    if (aberta) {
        Calcular(registro);
    }
}

wxString ClassDevolucaoCompra::NomeDaNota(const Json& registro) const
{
    const DataSet dados = database.Execute("SELECT numero, situacao, id FROM nota_fiscal WHERE u_delete IS NULL AND id = " + database.Escapar(Texto(registro, "/id_nota_fiscal")));
    if (dados.linhas.empty()) {
        return wxString();
    }
    const wxString& situacao = dados.linhas[0][1];
    return (dados.linhas[0][0].empty() ? L"Código " + dados.linhas[0][2] : "NF-e " + dados.linhas[0][0]) + (situacao == "A" ? L", autorizada" : situacao == "C" ? L", cancelada" :
        situacao == "J" ? L", rejeitada" : situacao == "R" ? L", rascunho" : L", sem resposta da Sefaz");
}

bool ClassDevolucaoCompra::Mudou(const Json& registro) const
{
    const DataSet dados = database.Execute("SELECT situacao, id_nota_fiscal, falha FROM devolucao_compra WHERE u_delete IS NULL AND id = " +
        database.Escapar(Texto(registro, "/id")));
    return !dados.linhas.empty() && (dados.linhas[0][0] != Texto(registro, "/situacao") || dados.linhas[0][1] != Texto(registro, "/id_nota_fiscal") ||
        dados.linhas[0][2] != Texto(registro, "/falha") || NomeDaNota(registro) != Texto(registro, "/nota"));
}

// As em aberto das compras dela e, das que foram abatidas, tambem as que nao estao mais.
void ClassDevolucaoCompra::CompletarParcelas(ClassCadastro& cadastro, Json& registro) const
{
    const bool aberta = Aberta(registro);
    Json& abatimentos = registro.at("financeiro").at("abatimentos");
    std::vector<wxString> gravadas;
    for (const Json& abatimento : abatimentos) {
        gravadas.push_back(Texto(abatimento, "/conta"));
    }
    const wxString em_aberto = "m.u_delete IS NULL AND m.data_pagto IS NULL AND m.tipo = 'P'";
    const DataSet dados = database.Execute("SELECT m.id, m.parcela, m.parcelas, m.data_vencimento, m.valor, CASE WHEN " + em_aberto + " THEN 1 ELSE 0 END, m.id_compra "
        "FROM movimento_financeiro m WHERE m.id IN " + Lista(gravadas) + (aberta ? " OR (" + em_aberto + " AND m.id_compra IN " + Lista(Compras(registro)) + ")" : wxString()) +
        " ORDER BY m.data_vencimento, m.id");
    for (const auto& linha : dados.linhas) {
        auto abatimento = std::find_if(abatimentos.begin(), abatimentos.end(), [&](const Json& outro) { return Texto(outro, "/conta") == linha[0]; });
        if (abatimento == abatimentos.end()) {
            Json nova = cadastro.NovoItem(Caminho("/financeiro/abatimentos"));
            nova["conta"] = NumeroDoId(linha[0]);
            nova["valor"] = 0;
            abatimentos.push_back(nova);
            abatimento = abatimentos.end() - 1;
        }
        (*abatimento)["compra"] = NumeroDoId(linha[6]);
        (*abatimento)["parcela"] = (linha[1] + " de " + linha[2]).utf8_string();
        (*abatimento)["data_vencimento"] = linha[3].Left(10).utf8_string();
        if (aberta) { // efetivada, fica o que foi gravado nela
            (*abatimento)["em_aberto"] = linha[5] == "1" ? (-DoBanco(linha[4])).Json() : Json(0);
        }
    }
}

void ClassDevolucaoCompra::ListarLotes(Json& item) const
{
    item["lotes"] = Json::array();
    const wxString produto = Texto(item, "/produto/id"), local = Texto(item, "/local/id");
    const ClassCompra::Controle controle = ClassCompra(database).ControleDoProduto(produto);
    if (!controle.estoque || controle.lote == "N" || local.empty()) {
        return;
    }
    const wxString da_compra = "CASE WHEN t.id IN (SELECT c.id_lote FROM produto_estoque c WHERE c.u_delete IS NULL AND c.id_compra_item = " +
        database.Escapar(Texto(item, "/id_compra_item")) + ") THEN 0 ELSE 1 END";
    for (const auto& linha : database.Execute("SELECT t.id, t.lote, t.validade, SUM(e.quantidade) FROM produto_lote t JOIN produto_estoque e ON e.id_lote = t.id "
        "WHERE e.u_delete IS NULL AND e.id_produto = " + database.Escapar(produto) + " AND e.id_local = " + database.Escapar(local) +
        " GROUP BY t.id, t.lote, t.validade HAVING SUM(e.quantidade) > 0.000001 ORDER BY " + da_compra + ", t.validade IS NULL, t.validade, t.id").linhas) {
        item["lotes"].push_back({ { "id_lote", NumeroDoId(linha[0]) }, { "lote", linha[1].utf8_string() },
            { "validade", linha[2].empty() ? Json() : Json(linha[2].Left(10).utf8_string()) }, { "saldo", DoBanco(linha[3]).Arredondar(3).Json() }, { "quantidade", 0 } });
    }
}

void ClassDevolucaoCompra::DividirLotes(Json& item) const
{
    Decimal falta = Numero(item, "/quantidade");
    for (Json& lote : item.at("lotes")) {
        const Decimal saldo = Numero(lote, "/saldo"), parte = falta.Sinal() <= 0 ? Decimal() : falta < saldo ? falta : saldo;
        lote["quantidade"] = parte.Json();
        falta = falta - parte;
    }
}

void ClassDevolucaoCompra::DevolverTudo(Json& registro)
{
    for (Json& item : registro.at("itens")) {
        item["quantidade"] = Procurar(item).Resta().Json();
        DividirLotes(item);
    }
    Calcular(registro);
}

void ClassDevolucaoCompra::Zerar(Json& registro)
{
    for (Json& item : registro.at("itens")) {
        item["quantidade"] = 0;
        DividirLotes(item);
    }
    Calcular(registro);
}

// Calcula ate aqui, e tira o que as outras ja levaram: assim a soma delas e sempre a da nota.
void ClassDevolucaoCompra::CalcularItem(Json& item)
{
    const auto encontrada = origens.find(Texto(item, "/id_compra_item"));
    if (encontrada == origens.end()) {
        return;
    }
    const Origem& origem = encontrada->second;
    const Decimal quantidade = Numero(item, "/quantidade"), ate_aqui = origem.devolvida + quantidade;
    const bool inteiro = !(ate_aqui < origem.quantidade); // tambem se entrou mais do que esta na nota
    Decimal total;
    for (size_t i = 0; i < Nomes().size(); i++) {
        Decimal valor;
        if (quantidade.Sinal() > 0 && origem.quantidade.Sinal() > 0) {
            valor = (inteiro ? origem.valores[i] : (origem.valores[i] * ate_aqui / origem.quantidade).Arredondar(2)) - origem.devolvidos[i];
        }
        if (valor.Sinal() < 0) { // uma devolucao do meio foi desfeita, e o arredondamento dela ficou nas outras
            valor = Decimal();
        }
        item[Nomes()[i].nome] = OuVazio(valor);
        total += Nomes()[i].diminui ? -valor : valor;
    }
    item["total"] = OuVazio(total);
    item["custo_unitario"] = origem.custo.empty() ? Json() : DoBanco(origem.custo).Json();
}

void ClassDevolucaoCompra::Calcular(Json& registro)
{
    Json& valores = registro.at("valores");
    Json& financeiro = registro.at("financeiro");
    std::vector<Decimal> somas(Nomes().size());
    Decimal total, abatido;
    const bool da_nota = Texto(registro, "/situacao") == "A"; // os valores sao os que foram para a Sefaz
    for (Json& item : registro.at("itens")) {
        if (!da_nota) {
            CalcularItem(item);
        }
        for (size_t i = 0; i < Nomes().size(); i++) {
            somas[i] += Decimal::DoJson(item.at(Nomes()[i].nome));
        }
        total += Numero(item, "/total");
    }
    for (size_t i = 0; i < Nomes().size(); i++) {
        valores[Nomes()[i].na_nota] = OuVazio(somas[i]);
    }
    valores["v_total"] = total.Json();
    for (const Json& abatimento : financeiro.at("abatimentos")) {
        abatido += Numero(abatimento, "/valor");
    }
    const bool gera = GeraFinanceiro(registro);
    financeiro["v_abatido"] = gera ? abatido.Json() : Json();
    financeiro["v_receber"] = gera ? (total - abatido).Json() : Json();
}

void ClassDevolucaoCompra::Distribuir(Json& registro) const
{
    Decimal falta = GeraFinanceiro(registro) ? Numero(registro, "/valores/v_total") : Decimal();
    Json& abatimentos = registro.at("financeiro").at("abatimentos");
    std::vector<Json*> ordem;
    for (Json& abatimento : abatimentos) {
        ordem.push_back(&abatimento);
    }
    std::stable_sort(ordem.begin(), ordem.end(), [](const Json* um, const Json* outro) { return Texto(*um, "/data_vencimento") < Texto(*outro, "/data_vencimento"); });
    std::map<wxString, Decimal> das_compras;
    if (falta.Sinal() > 0) {
        for (const Json& item : registro.at("itens")) {
            das_compras[Texto(item, "/compra")] += Numero(item, "/total");
        }
    }
    std::map<const Json*, Decimal> partes;
    const auto abater = [&](const Json* abatimento, const Decimal& maximo) {
        const Decimal aberto = Numero(*abatimento, "/em_aberto") - partes[abatimento], parte = maximo.Sinal() <= 0 || aberto.Sinal() <= 0 ? Decimal() : maximo < aberto ? maximo : aberto;
        partes[abatimento] += parte;
        falta = falta - parte;
        return parte;
    };
    for (const Json* abatimento : ordem) {
        Decimal& da_compra = das_compras[Texto(*abatimento, "/compra")];
        da_compra = da_compra - abater(abatimento, da_compra < falta ? da_compra : falta);
    }
    for (Json* abatimento : ordem) { // o que passou das parcelas dela vai para as outras
        abater(abatimento, falta);
        (*abatimento)["valor"] = partes[abatimento].Json();
    }
    registro["financeiro"]["v_abatido"] = GeraFinanceiro(registro) ? (Numero(registro, "/valores/v_total") - falta).Json() : Json();
    registro["financeiro"]["v_receber"] = GeraFinanceiro(registro) ? falta.Json() : Json();
}

// ---- Gravar

void ClassDevolucaoCompra::Enxugar(Json& registro) const
{
    const auto tirar = [](Json& lista, const char* campo) {
        Json ficam = Json::array();
        for (const Json& item : lista) {
            if (Numero(item, campo).Sinal() != 0) {
                ficam.push_back(item);
            }
        }
        lista = ficam;
    };
    tirar(registro.at("itens"), "/quantidade");
    for (Json& item : registro.at("itens")) {
        tirar(item.at("lotes"), "/quantidade");
        for (Json& lote : item.at("lotes")) {
            lote["saldo"] = nullptr; // e o de agora, e nao o de quando for lido de novo
        }
    }
    tirar(registro.at("financeiro").at("abatimentos"), "/valor");
    if (!GeraFinanceiro(registro)) {
        registro["financeiro"]["abatimentos"] = Json::array();
    }
}

void ClassDevolucaoCompra::ConferirItem(const Json& item, const Json& registro) const
{
    const auto falha = [&](const wxString& mensagem) { return CampoException(Nome(item) + ": " + mensagem, "/itens"); };
    const Origem& origem = Procurar(item);
    const Decimal quantidade = Numero(item, "/quantidade");
    if (quantidade.Sinal() < 0) {
        throw falha(L"a quantidade não pode ser negativa.");
    }
    if (quantidade != quantidade.Arredondar(3)) {
        throw falha(L"a quantidade pode ter até 3 casas depois da vírgula.");
    }
    if (quantidade > origem.Resta()) {
        throw falha(origem.devolvida.Sinal() == 0 ? wxString::Format(L"a quantidade passa do que entrou na compra %s, que é %s.", origem.compra, ::Mostrar(origem.entrou)) :
            origem.Resta().Sinal() <= 0 ? wxString::Format(L"tudo o que entrou na compra %s já foi devolvido.", origem.compra) :
            wxString::Format(L"a quantidade passa do que ainda pode voltar. Na compra %s entraram %s, %s já foram devolvidos, e restam %s.", origem.compra,
                ::Mostrar(origem.entrou), ::Mostrar(origem.devolvida), ::Mostrar(origem.Resta())));
    }
    const ClassCompra::Controle controle = ClassCompra(database).ControleDoProduto(Texto(item, "/produto/id"));
    if (!controle.estoque) {
        return;
    }
    const wxString local = Texto(item, "/local/id");
    if (local.empty()) {
        throw falha(L"escolha o local de onde a mercadoria sai.");
    }
    const DataSet dados = database.Execute("SELECT nome, ativo, id_empresa FROM local_estoque WHERE id = " + database.Escapar(local));
    if (!dados.linhas.empty() && dados.linhas[0][1] != "1") {
        throw falha(wxString::Format(L"o local \"%s\" não está ativo.", dados.linhas[0][0]));
    }
    if (!dados.linhas.empty() && dados.linhas[0][2] != Texto(registro, "/empresa/id")) {
        throw falha(wxString::Format(L"o local \"%s\" é de outra empresa.", dados.linhas[0][0]));
    }
    if (controle.lote == "N") {
        return;
    }
    Decimal soma;
    for (const Json& lote : item.at("lotes")) {
        const Decimal parte = Numero(lote, "/quantidade");
        if (parte.Sinal() < 0) {
            throw falha(L"a quantidade de um lote não pode ser negativa.");
        }
        soma += parte;
    }
    if (soma != quantidade) {
        throw falha(wxString::Format(L"a quantidade é %s, e a soma dos lotes, %s. Acerte na aba Lotes, que mostra os que têm saldo neste local, ou escolha outro local.",
            ::Mostrar(quantidade), ::Mostrar(soma)));
    }
}

void ClassDevolucaoCompra::ConferirFinanceiro(const Json& registro) const
{
    if (!GeraFinanceiro(registro)) {
        return;
    }
    const auto falha = [](const wxString& mensagem) { return CampoException(mensagem, "/financeiro/abatimentos"); };
    for (const Json& abatimento : registro.at("financeiro").at("abatimentos")) {
        const Decimal valor = Numero(abatimento, "/valor"), aberto = Numero(abatimento, "/em_aberto");
        const wxString conta = wxString::Format(L"Na parcela %s, que vence em %s, ", Texto(abatimento, "/parcela"), Dia(Texto(abatimento, "/data_vencimento")));
        if (valor.Sinal() < 0) {
            throw falha(conta + L"o valor a abater não pode ser negativo.");
        }
        if (valor != valor.Arredondar(2)) {
            throw falha(conta + L"o valor a abater pode ter até 2 casas depois da vírgula.");
        }
        if (valor > aberto) {
            throw falha(conta + (aberto.Sinal() == 0 ? wxString(L"não há mais nada em aberto para abater. Ela foi paga, remanejada ou já abatida.") :
                wxString::Format(L"o valor a abater passa do que está em aberto, que é %s.", Dinheiro(aberto))));
        }
    }
    const Decimal receber = Numero(registro, "/financeiro/v_receber");
    if (receber.Sinal() < 0) {
        throw falha(wxString::Format(L"O abatimento das parcelas soma %s, e a devolução, só %s. Diminua o que é abatido, ou clique em Sugerir.",
            Dinheiro(Numero(registro, "/financeiro/v_abatido")), Dinheiro(Numero(registro, "/valores/v_total"))));
    }
    const wxString vencimento = Texto(registro, "/financeiro/vencimento");
    if (receber.Sinal() > 0 && vencimento.empty()) {
        throw CampoException(wxString::Format(L"Preencha o vencimento da conta a receber: %s da devolução não são abatidos das parcelas.", Dinheiro(receber)), "/financeiro/vencimento");
    }
    if (receber.Sinal() > 0 && vencimento < Texto(registro, "/data")) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"O vencimento da conta a receber não pode ser antes da devolução.", "/financeiro/vencimento");
    }
    ClassFinanceiro(database).ConferirPlano(Texto(registro, "/financeiro/plano_contas/id"), "/financeiro/plano_contas");
}

void ClassDevolucaoCompra::Conferir(const Json& registro)
{
    const wxString data = Texto(registro, "/data");
    if (registro.at("itens").empty()) {
        throw CampoException(Texto(registro, "/fornecedor/id").empty() ? wxString(L"Escolha antes a compra, no botão em cima dos itens.") :
            wxString(L"Informe a quantidade a devolver de ao menos um item. Para devolver a compra inteira, clique em Devolver tudo."), "/itens");
    }
    if (data > wxString(wxDateTime::Today().FormatISODate())) {
        throw CampoException(L"A data da devolução não pode ser depois de hoje.", "/data");
    }
    const DataSet compras = database.Execute("SELECT id, situacao, data_entrada, u_delete, id_empresa, id_fornecedor FROM compra WHERE id IN " + Lista(Compras(registro)));
    for (const auto& compra : compras.linhas) {
        if (compra[1] != "E" || !compra[3].empty()) {
            throw ERPException(wxString::Format(L"A compra %s não está mais efetivada, e não pode ser devolvida.", compra[0]));
        }
        if (compra[4] != Texto(registro, "/empresa/id") || compra[5] != Texto(registro, "/fornecedor/id")) {
            throw ERPException(wxString::Format(L"A compra %s é de outro fornecedor ou de outra empresa, e não pode ficar nesta devolução.", compra[0]));
        }
        if (!data.empty() && data < compra[2].Left(10)) {
            throw CampoException(wxString::Format(L"A devolução não pode ser antes da entrada da compra %s, em %s.", compra[0], Dia(compra[2])), "/data");
        }
    }
    for (const Json& item : registro.at("itens")) {
        ConferirItem(item, registro);
    }
    ConferirFinanceiro(registro);
}

void ClassDevolucaoCompra::ConferirSituacao(const wxString& id, const wxString& acao) const
{
    const DataSet dados = database.Execute("SELECT situacao FROM devolucao_compra WHERE id = " + database.Escapar(id));
    const wxString situacao = dados.linhas.empty() ? wxString("D") : dados.linhas[0][0];
    if (situacao == "D" || (situacao == "A" && (acao == "alterada" || acao == "efetivada"))) {
        return;
    }
    if (acao == "emitida" && situacao != "C") {
        throw ERPException(situacao == "E" ? L"Esta devolução foi efetivada sem a nota. Para gerar a nota, desfaça antes, no botão Desfazer." : L"Esta devolução já tem a nota.");
    }
    if (situacao == "N") {
        throw ERPException(wxString::Format(L"Esta devolução está com a nota gerada, e não pode ser %s. %s", acao, acao == "efetivada" ?
            wxString(L"Ela é efetivada sozinha quando a Sefaz autoriza a nota.") : wxString(L"Desfaça antes, no botão Desfazer, que exclui o rascunho da nota.")));
    }
    if (situacao == "A") {
        throw ERPException(wxString::Format(L"A nota desta devolução já foi autorizada, e a devolução não pode ser %s. Para voltar atrás, cancele a nota.", acao));
    }
    if (situacao == "C") {
        throw ERPException(wxString::Format(L"Esta devolução foi cancelada com a nota dela, e não pode ser %s. Comece outra.", acao));
    }
    throw ERPException(acao == "efetivada" ? wxString(L"Esta devolução já foi efetivada.") :
        wxString::Format(L"Esta devolução está efetivada, e não pode ser %s. Desfaça antes, no botão Desfazer.", acao));
}

// ---- Efetivar

std::vector<wxString> ClassDevolucaoCompra::Avisos(const Json& registro) const
{
    std::vector<wxString> avisos;
    for (const auto& linha : database.Execute("SELECT id, modelo, numero FROM compra WHERE id IN " + Lista(Compras(registro)) +
            " ORDER BY id").linhas) {
        if (Texto(registro, "/situacao") == "A") {
            continue;
        }
        if (linha[1] == "00") {
            avisos.push_back(wxString::Format(L"A compra %s entrou sem nota. A devolução fica só no estoque e no financeiro.", linha[0]));
        }
        else if (linha[1] == "01") {
            avisos.push_back(wxString::Format(L"A compra %s entrou com nota em papel. A devolução fica só no estoque e no financeiro. Confirme com o contador o documento que acompanha a mercadoria.",
                linha[0]));
        }
        else {
            avisos.push_back(wxString::Format(L"A devolução da nota %s vai ficar sem nota fiscal. Para emitir a nota, cancele aqui e use o botão Gerar nota, que efetiva a devolução quando a "
                L"Sefaz autorizar.", linha[2]));
        }
    }
    bool sem_estoque = false;
    for (const Json& item : registro.at("itens")) {
        sem_estoque = sem_estoque || !ClassCompra(database).ControleDoProduto(Texto(item, "/produto/id")).estoque;
    }
    if (sem_estoque) {
        avisos.push_back(L"Há produto que não controla estoque: ele não gera movimento.");
    }
    bool sem_repor = false;
    for (const Json& item : registro.at("itens")) {
        const Origem& origem = Procurar(item);
        if (item.at("repor") == true) {
            const Decimal quantidade = Numero(item, "/quantidade"), volta = quantidade < origem.do_pedido ? quantidade : origem.do_pedido;
            avisos.push_back(wxString::Format(L"%s: %s voltam a faltar no pedido %s, para o fornecedor repor.", Nome(item), ::Mostrar(volta), origem.pedidos));
        }
        sem_repor = sem_repor || (item.at("repor") != true && !origem.pedidos.empty());
    }
    if (sem_repor) {
        avisos.push_back(L"Há item que veio de um pedido de compra e não está marcado como O fornecedor vai repor. No pedido, ele continua como recebido.");
    }
    if (!GeraFinanceiro(registro)) {
        avisos.push_back(L"Nada muda no financeiro, porque Acertar no financeiro está desmarcado.");
    }
    return avisos;
}

ClassDevolucaoCompra::Previa ClassDevolucaoCompra::Preparar(const wxString& id)
{
    ConferirSituacao(id, "efetivada");
    ClassCadastro cadastro("devolucao_compra", database);
    Previa previa;
    previa.devolucao = cadastro.Ler(id);
    Completar(cadastro, previa.devolucao);
    Enxugar(previa.devolucao);
    Conferir(previa.devolucao);
    previa.avisos = Avisos(previa.devolucao);
    for (const Json& item : previa.devolucao.at("itens")) {
        const ClassCompra::Controle controle = ClassCompra(database).ControleDoProduto(Texto(item, "/produto/id"));
        previa.movimentos += !controle.estoque ? 0 : controle.lote == "N" ? 1 : item.at("lotes").size();
    }
    return previa;
}

// Antes de ler: quem chegar depois espera, e le o que este gravou.
void ClassDevolucaoCompra::Prender(const wxString& id)
{
    const wxString itens = "SELECT id_compra_item FROM devolucao_compra_item WHERE u_delete IS NULL AND id_devolucao_compra = " + database.Escapar(id);
    const wxString compras = "SELECT id_compra FROM compra_item WHERE id IN (" + itens + ")";
    database.Execute("UPDATE compra SET ts_edit = ts_edit WHERE id IN (" + compras + ")");
    database.Execute("UPDATE devolucao_compra SET u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE id = " + database.Escapar(id));
    database.Execute("UPDATE produto SET ts_edit = ts_edit WHERE id IN (SELECT id_produto FROM compra_item WHERE id IN (" + itens + "))");
    database.Execute("UPDATE movimento_financeiro SET ts_edit = ts_edit WHERE id_compra IN (" + compras + ") OR id_devolucao = " + database.Escapar(id));
    ClassRecebimentoPedido(database).PrenderDevolucao(id);
}

wxString ClassDevolucaoCompra::Descricao(const Json& registro) const
{
    wxString notas;
    for (const auto& linha : database.Execute("SELECT id, numero FROM compra WHERE id IN " + Lista(Compras(registro)) + " ORDER BY id").linhas) {
        notas += (notas.empty() ? "" : ", ") + (linha[1].empty() ? "compra " + linha[0] : "nota " + linha[1]);
    }
    return L"Devolução " + Texto(registro, "/id") + ", da " + notas + ", a " + Texto(registro, "/fornecedor/nome");
}

void ClassDevolucaoCompra::Efetivar(const Previa& previa)
{
    Transacao transacao(database);
    EfetivarPresa(previa);
    transacao.Confirmar();
}

static wxString Colunas(const Json& onde, bool na_nota) // para um update
{
    wxString sql;
    for (const ValorDevolvido& valor : Nomes()) {
        sql += (na_nota ? valor.na_nota : valor.nome) + " = " + Decimal::DoJson(onde.at(na_nota ? valor.na_nota : valor.nome)).Texto(2) + ", ";
    }
    return sql;
}

void ClassDevolucaoCompra::GravarValores(const Json& registro)
{
    for (const Json& item : registro.at("itens")) {
        database.Execute("UPDATE devolucao_compra_item SET " + Colunas(item, false) + "total = " + Numero(item, "/total").Texto(2) + " WHERE id = " +
            database.Escapar(Texto(item, "/id")));
    }
    const bool gera = GeraFinanceiro(registro);
    database.Execute("UPDATE devolucao_compra SET " + Colunas(registro.at("valores"), true) + "v_total = " + Numero(registro, "/valores/v_total").Texto(2) +
        ", v_abatido = " + (gera ? Numero(registro, "/financeiro/v_abatido").Texto(2) : wxString("NULL")) + ", v_receber = " +
        (gera ? Numero(registro, "/financeiro/v_receber").Texto(2) : wxString("NULL")) + " WHERE id = " + database.Escapar(Texto(registro, "/id")));
}

void ClassDevolucaoCompra::EfetivarPresa(const Previa& previa)
{
    const wxString id = Texto(previa.devolucao, "/id");
    Prender(id);
    const Previa agora = Preparar(id);
    if (agora.devolucao != previa.devolucao || agora.movimentos != previa.movimentos) {
        throw ERPException(L"A devolução, uma parcela ou o saldo de um lote mudou enquanto esta tela estava aberta. Clique em Efetivar de novo para conferir.");
    }
    const Json& registro = agora.devolucao;
    GravarValores(registro);
    GravarEstoque(registro);
    Abater(registro);
    GravarConta(registro);
    database.Execute("UPDATE devolucao_compra SET situacao = 'E', falha = NULL, u_efetivacao = " + SqlUsuario() + ", ts_efetivacao = " + database.SqlAgora() +
        " WHERE id = " + database.Escapar(id));
    ClassRecebimentoPedido(database).Repor(id);
}

void ClassDevolucaoCompra::GravarEstoque(const Json& registro)
{
    ClassEstoque estoque(database);
    const ClassCompra compra(database);
    const wxString historico = Descricao(registro).Left(100);
    for (const Json& item : registro.at("itens")) {
        const wxString produto = Texto(item, "/produto/id"), local = Texto(item, "/local/id");
        const ClassCompra::Controle controle = compra.ControleDoProduto(produto);
        if (!controle.estoque) {
            continue;
        }
        const wxString custo = Texto(item, "/custo_unitario").empty() ? wxString("NULL") : Numero(item, "/custo_unitario").Texto(0);
        const auto lancar = [&](const wxString& lote, const Decimal& quantidade) {
            estoque.Guardar({ produto, local, lote });
            database.Execute("INSERT INTO produto_estoque(id_produto, id_local, id_lote, data, tipo, historico, quantidade, custo_unitario, id_devolucao_item, "
                "u_insert, ts_insert) VALUES(" + database.Escapar(produto) + ", " + database.Escapar(local) + ", " + SqlTexto(lote) + ", " +
                database.Escapar(Texto(registro, "/data")) + ", 'S', " + database.Escapar(historico) + ", " + (-quantidade).Texto(0) + ", " + custo + ", " +
                database.Escapar(Texto(item, "/id")) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
            estoque.Conferir(); // ja aqui: o mesmo lugar pode estar em outro item
        };
        if (controle.lote == "N") {
            lancar(wxString(), Numero(item, "/quantidade"));
            continue;
        }
        for (const Json& lote : item.at("lotes")) {
            lancar(Texto(lote, "/id_lote"), Numero(lote, "/quantidade"));
        }
    }
}

// A parcela que zera e excluida, e o zero no valor diz que foi aqui.
void ClassDevolucaoCompra::Abater(const Json& registro)
{
    for (const Json& abatimento : registro.at("financeiro").at("abatimentos")) {
        const Decimal aberto = Numero(abatimento, "/em_aberto"), resta = aberto - Numero(abatimento, "/valor");
        database.Execute("UPDATE movimento_financeiro SET valor = " + (-resta).Texto(2) + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() +
            (resta.Sinal() == 0 ? ", " + SqlExcluido() : wxString()) + " WHERE id = " + database.Escapar(Texto(abatimento, "/conta")));
        database.Execute("UPDATE devolucao_compra_abatimento SET em_aberto = " + aberto.Texto(2) + " WHERE id = " + database.Escapar(Texto(abatimento, "/id")));
    }
}

void ClassDevolucaoCompra::GravarConta(const Json& registro)
{
    const Decimal receber = Numero(registro, "/financeiro/v_receber");
    if (!GeraFinanceiro(registro) || receber.Sinal() <= 0) {
        return;
    }
    const Json& financeiro = registro.at("financeiro");
    database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, id_empresa, id_pessoa, id_forma_pagamento, id_plano_contas, id_centro_custo, "
        "historico, id_devolucao, u_insert, ts_insert) VALUES('R', 0, " + database.Escapar(Texto(registro, "/data")) + ", " +
        database.Escapar(Texto(registro, "/empresa/id")) + ", " + database.Escapar(Texto(registro, "/fornecedor/id")) + ", " +
        SqlTexto(Texto(financeiro, "/forma_pagamento/id")) + ", " + SqlTexto(Texto(financeiro, "/plano_contas/id")) + ", " +
        SqlTexto(Texto(financeiro, "/centro_custo/id")) + ", " + database.Escapar(Descricao(registro).Left(255)) + ", " +
        database.Escapar(Texto(registro, "/id")) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
    ClassFinanceiro(database).IncluirParcelas(wxString::Format("%lld", database.UltimoId()), { { Texto(financeiro, "/vencimento"), receber } });
}

// ---- Desfazer

wxString ClassDevolucaoCompra::Quem(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT u_efetivacao, ts_efetivacao FROM devolucao_compra WHERE ts_efetivacao IS NOT NULL AND id = " + database.Escapar(id));
    return dados.linhas.empty() ? wxString() : wxString::Format(L"Efetivada por %s em %s.", ClassUsuario(database).Nome(dados.linhas[0][0]),
        Dia(dados.linhas[0][1]) + dados.linhas[0][1].Mid(10, 6));
}

wxString ClassDevolucaoCompra::ConferirDesfazer(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT n.situacao FROM devolucao_compra v LEFT JOIN nota_fiscal n ON n.id = v.id_nota_fiscal WHERE v.id = " + database.Escapar(id));
    const wxString nota = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    if (!nota.empty() && nota != "C") {
        throw ERPException(L"Esta devolução tem uma nota autorizada. Cancele a nota, e a devolução é desfeita junto.");
    }
    return nota == "C" ? "C" : "D";
}

void ClassDevolucaoCompra::Desfazer(const wxString& id)
{
    Transacao transacao(database);
    DesfazerPresa(id, ConferirDesfazer(id));
    transacao.Confirmar();
}

void ClassDevolucaoCompra::DesfazerPresa(const wxString& id, const wxString& situacao)
{
    Prender(id);
    const DataSet dados = database.Execute("SELECT situacao FROM devolucao_compra WHERE u_delete IS NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty() || dados.linhas[0][0] != "E") {
        throw ERPException(L"Esta devolução não está efetivada.");
    }
    ExcluirConta(id);
    VoltarParcelas(id);
    VoltarEstoque(id);
    database.Execute("UPDATE devolucao_compra SET situacao = " + database.Escapar(situacao) + ", falha = NULL, u_efetivacao = NULL, ts_efetivacao = NULL WHERE id = " +
        database.Escapar(id));
    ClassRecebimentoPedido(database).Repor(id);
}

void ClassDevolucaoCompra::ExcluirConta(const wxString& id)
{
    const wxString da_devolucao = "m.id_devolucao = " + database.Escapar(id);
    const DataSet recebidas = database.Execute("SELECT m.id FROM movimento_financeiro m WHERE m.u_delete IS NULL AND m.data_pagto IS NOT NULL AND " + da_devolucao +
        " ORDER BY m.id LIMIT 1");
    if (!recebidas.linhas.empty()) {
        throw ERPException(wxString::Format(L"A conta a receber desta devolução já foi recebida, no total ou em parte. Estorne antes o recebimento, no botão Baixas da conta a receber %s.",
            recebidas.linhas[0][0]));
    }
    const DataSet remanejadas = database.Execute("SELECT r.id_novo FROM movimento_financeiro m JOIN movimento_financeiro_remanejado r ON r.id_antigo = m.id WHERE "
        "r.u_delete IS NULL AND " + da_devolucao + " ORDER BY m.id LIMIT 1");
    if (!remanejadas.linhas.empty()) {
        throw ERPException(wxString::Format(L"A conta a receber desta devolução foi remanejada. Desfaça antes o remanejamento, na conta a receber %s.", remanejadas.linhas[0][0]));
    }
    database.Execute("UPDATE movimento_financeiro SET " + SqlExcluido() + " WHERE u_delete IS NULL AND id_devolucao = " + database.Escapar(id));
}

void ClassDevolucaoCompra::VoltarParcelas(const wxString& id)
{
    ClassFinanceiro financeiro(database);
    for (const auto& linha : database.Execute("SELECT id_movimento_financeiro, valor FROM devolucao_compra_abatimento WHERE u_delete IS NULL AND id_devolucao_compra = " +
        database.Escapar(id) + " ORDER BY id").linhas) {
        const auto ler = [&](const wxString& conta) {
            return database.Execute("SELECT valor, u_delete, data_pagto, parcela, parcelas, data_vencimento FROM movimento_financeiro WHERE id = " + database.Escapar(conta)).linhas.at(0);
        };
        wxString conta = linha[0];
        std::vector<wxString> parcela = ler(conta);
        const DataSet remanejada = database.Execute("SELECT id_novo FROM movimento_financeiro_remanejado WHERE u_delete IS NULL AND id_antigo = " + database.Escapar(conta) + " LIMIT 1");
        if (!remanejada.linhas.empty()) {
            throw ERPException(wxString::Format(L"A parcela %s de %s, que venceria em %s, foi remanejada depois da devolução. Desfaça antes o remanejamento, na conta a pagar %s.",
                parcela[3], parcela[4], Dia(parcela[5]), remanejada.linhas[0][0]));
        }
        const bool zerada = !parcela[1].empty() && DoBanco(parcela[0]).Sinal() == 0;
        if (!parcela[1].empty() && !zerada) { // o estorno de uma baixa a juntou com a outra parte da conta
            conta = financeiro.Vigente(conta);
            parcela = ler(conta);
        }
        if (!parcela[2].empty()) {
            throw ERPException(wxString::Format(L"A parcela %s de %s, que vence em %s, foi paga depois da devolução. Estorne antes o pagamento, no botão Baixas da conta a pagar %s.",
                parcela[3], parcela[4], Dia(parcela[5]), conta));
        }
        database.Execute("UPDATE movimento_financeiro SET valor = " + (DoBanco(parcela[0]) - DoBanco(linha[1])).Texto(2) + ", u_edit = " + SqlUsuario() + ", ts_edit = " +
            database.SqlAgora() + ", u_delete = NULL, ts_delete = NULL WHERE id = " + database.Escapar(conta));
        financeiro.JuntarPartes(conta);
    }
}

void ClassDevolucaoCompra::VoltarEstoque(const wxString& id)
{
    database.Execute("UPDATE produto_estoque SET " + SqlExcluido() + " WHERE u_delete IS NULL AND id_devolucao_item IN (SELECT id FROM devolucao_compra_item WHERE "
        "id_devolucao_compra = " + database.Escapar(id) + ")"); // so aumenta o saldo
}

// ---- Nas outras telas

void ClassDevolucaoCompra::RecusarMovimento(ClassDatabase& database, const wxString& id, const wxString& acao)
{
    const DataSet dados = database.Execute("SELECT i.id_devolucao_compra FROM produto_estoque e JOIN devolucao_compra_item i ON i.id = e.id_devolucao_item WHERE e.id = " +
        database.Escapar(id));
    if (!dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"Este movimento veio da devolução de compra %s. Para %s, desfaça a devolução, em Operações > Compras.", dados.linhas[0][0], acao));
    }
}

void ClassDevolucaoCompra::RecusarConta(ClassDatabase& database, const wxString& id, const wxString& acao)
{
    const DataSet dados = database.Execute("SELECT id_devolucao FROM movimento_financeiro WHERE id_devolucao IS NOT NULL AND id = " + database.Escapar(id));
    if (!dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"Esta conta veio da devolução de compra %s. Para %s, desfaça a devolução, em Operações > Compras.", dados.linhas[0][0], acao));
    }
}

void ClassDevolucaoCompra::RecusarEstorno(ClassDatabase& database, const wxString& compra)
{
    const DataSet dados = database.Execute("SELECT v.id FROM devolucao_compra v JOIN devolucao_compra_item d ON d.id_devolucao_compra = v.id JOIN compra_item i ON "
        "i.id = d.id_compra_item WHERE v.u_delete IS NULL AND d.u_delete IS NULL AND v.situacao NOT IN ('D', 'C') AND i.id_compra = " + database.Escapar(compra) + " ORDER BY v.id LIMIT 1");
    if (!dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"Esta compra tem a devolução %s, efetivada ou com a nota gerada. Desfaça antes a devolução, em Operações > Compras > Devolução de compra.", dados.linhas[0][0]));
    }
}
