#include "ClassPedidoCompra.h"
#include "ClassFinanceiro.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/filename.h>
#include <algorithm>
#include <map>

using Json = ClassPedidoCompra::Json;
using Caminho = Json::json_pointer;
using Parcela = ClassParcelas::Parcela;

static const Caminho PREVISTAS("/financeiro/previstas");

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

// ---- Contas

const ClassRateio& ClassPedidoCompra::Rateio(void)
{
    static const ClassRateio rateio({ { "v_desconto", Caminho("/desconto"), true }, { "v_frete", Caminho("/frete") }, { "v_seguro", Caminho("/seguro") },
        { "v_outras", Caminho("/outras") }, { "v_ipi", Caminho("/v_ipi") }, { "v_st", Caminho("/v_st") } });
    return rateio;
}

void ClassPedidoCompra::Calcular(Json& pedido)
{
    for (Json& item : pedido.at("itens")) {
        wxString primeira;
        for (const Json& entrega : item.at("entregas")) {
            const wxString data = Texto(entrega, "/data"); // em ISO, a ordem do texto e a das datas
            if (!data.empty() && (primeira.empty() || data < primeira)) {
                primeira = data;
            }
        }
        if (!primeira.empty()) {
            item["data_entrega"] = primeira.utf8_string();
        }
        CalcularFalta(pedido, item);
    }
    Rateio().Calcular(pedido);
}

void ClassPedidoCompra::CalcularFalta(const Json& pedido, Json& item)
{
    const Decimal falta = Numero(item, "/quantidade") - Numero(item, "/quantidade_cancelada") - Numero(item, "/quantidade_recebida");
    item["quantidade_falta"] = Texto(pedido, "/situacao") == "C" || falta.Sinal() <= 0 ? Json() : falta.Json();
}

void ClassPedidoCompra::CalcularItem(const Json& pedido, Json& item)
{
    ClassRateio::CalcularItem(pedido, item, Calcular);
}

Json ClassPedidoCompra::Vigente(const Json& pedido)
{
    Json vigente = pedido;
    Json& itens = vigente["itens"] = Json::array();
    bool mudou = false;
    for (Json item : pedido.at("itens")) {
        const Decimal quantidade = Numero(item, "/quantidade"), resta = quantidade - Numero(item, "/quantidade_cancelada");
        if (resta != quantidade) {
            mudou = true;
            if (resta.Sinal() <= 0) {
                continue;
            }
            const auto parte = [&](Json& valor, int casas) { valor = (Decimal::DoJson(valor) * resta / quantidade).Arredondar(casas).Json(); };
            item["quantidade"] = resta.Json();
            item["mudou"] = "";
            parte(item["valor_total"], 2);
            for (const ClassRateio::Valor& valor : Rateio().Valores()) {
                parte(item[valor.no_item], 2);
            }
            for (Json& entrega : item.at("entregas")) {
                parte(entrega["quantidade"], 4);
            }
        }
        itens.push_back(item);
    }
    if (mudou) {
        vigente["rateados"] = ""; // cada item ja tem a parte dele, e o total passa a ser a soma
        Rateio().Calcular(vigente);
    }
    return vigente;
}

Decimal ClassPedidoCompra::TotalDoItem(const Json& item)
{
    Decimal total = Numero(item, "/valor_total");
    for (const ClassRateio::Valor& valor : Rateio().Valores()) {
        const Decimal parte = Decimal::DoJson(item.at(valor.no_item));
        total += valor.diminui ? -parte : parte;
    }
    return total;
}

std::vector<Parcela> ClassPedidoCompra::Entregas(const Json& registro)
{
    std::map<wxString, Decimal> dias;
    if (Texto(registro, "/situacao") == "C") {
        return {};
    }
    const Json pedido = Vigente(registro);
    for (const Json& item : pedido.at("itens")) {
        const Decimal total = TotalDoItem(item);
        const Json& entregas = item.at("entregas");
        if (entregas.empty()) {
            const wxString data = Texto(item, "/data_entrega");
            dias[data.empty() ? Texto(pedido, "/data_entrega") : data] += total;
            continue;
        }
        Decimal soma, acumulado, dividido;
        for (const Json& entrega : entregas) {
            soma += Numero(entrega, "/quantidade");
        }
        for (const Json& entrega : entregas) { // arredonda no acumulado, para a soma ser sempre o total
            acumulado += Numero(entrega, "/quantidade");
            const Decimal ate_aqui = soma > 0 ? (total * acumulado / soma).Arredondar(2) : Decimal();
            dias[Texto(entrega, "/data")] += ate_aqui - dividido;
            dividido = ate_aqui;
        }
    }
    std::vector<Parcela> lista;
    for (const auto& dia : dias) {
        if (!dia.first.empty() && dia.second.Sinal() > 0) {
            lista.push_back({ dia.first, dia.second });
        }
    }
    return lista;
}

std::vector<Parcela> ClassPedidoCompra::Previstas(const Json& pedido) const
{
    const std::vector<Parcela> entregas = Entregas(pedido);
    const wxString id = Texto(pedido, "/financeiro/condicao_pagamento/id");
    if (id.empty() || entregas.empty()) {
        return entregas;
    }
    const ClassParcelas::Condicao condicao = ClassParcelas::Ler(database, id);
    std::map<wxString, Decimal> dias;
    for (const Parcela& entrega : entregas) {
        for (const Parcela& parcela : ClassParcelas::Gerar(entrega.valor, entrega.vencimento, condicao)) {
            dias[parcela.vencimento] += parcela.valor;
        }
    }
    std::vector<Parcela> lista;
    for (const auto& dia : dias) {
        lista.push_back({ dia.first, dia.second });
    }
    return lista;
}

void ClassPedidoCompra::Completar(Json& pedido) const
{
    std::vector<Parcela> parcelas;
    try {
        parcelas = Previstas(pedido);
    }
    catch (const ERPException&) {
        parcelas.clear(); // um valor que nao da um centavo para cada parcela: e so uma previsao
    }
    Json lista = Json::array();
    for (const Parcela& parcela : parcelas) {
        lista.push_back({ { "data_vencimento", parcela.vencimento.utf8_string() }, { "valor", parcela.valor.Json() } });
    }
    pedido[PREVISTAS] = lista;
}

ClassPedidoCompra::Preco ClassPedidoCompra::UltimoPreco(const wxString& produto, const wxString& fornecedor, const Json& item) const
{
    const DataSet dados = database.Execute("SELECT c.id_fornecedor, p.nome, c.data_entrada, i.valor_total, i.desconto, i.quantidade_estoque, u.sigla "
        "FROM compra_item i JOIN compra c ON c.id = i.id_compra JOIN pessoa p ON p.id = c.id_fornecedor JOIN produto t ON t.id = i.id_produto "
        "LEFT JOIN unidade u ON u.id = t.id_unidade WHERE i.u_delete IS NULL AND c.u_delete IS NULL AND c.situacao = 'E' AND i.quantidade_estoque > 0 "
        "AND i.id_produto = " + database.Escapar(produto) + (fornecedor.empty() ? wxString() : " AND c.id_fornecedor = " + database.Escapar(fornecedor)) +
        " ORDER BY c.data_entrada DESC, c.id DESC, i.id DESC LIMIT 1");
    if (dados.linhas.empty()) {
        return {};
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    Decimal total, desconto, quantidade;
    Decimal::Ler(linha[3], total);
    Decimal::Ler(linha[4], desconto);
    Decimal::Ler(linha[5], quantidade);
    const auto dinheiro = [](const Decimal& valor) { // centavos, ou mais casas se ele tiver
        const Decimal preco = valor.Arredondar(4);
        return FormatarNumero(preco.Texto(2), preco == preco.Arredondar(2) ? 2 : 4);
    };
    const Decimal preco = (total - desconto) / quantidade, fator = Numero(item, "/fator");
    const wxString unidade = Texto(item, "/unidade");
    wxString texto = "R$ " + dinheiro(preco) + (linha[6].empty() ? wxString() : " por " + linha[6]);
    if (fator.Sinal() > 0 && fator != Decimal(1)) {
        texto += " (R$ " + dinheiro(preco * fator) + (unidade.empty() ? wxString(" na unidade do pedido)") : " por " + unidade + ")");
    }
    texto += L", em " + DataNaTela(Json(linha[2].Left(10).utf8_string())) + ", de " + linha[1];
    return { linha[0], texto };
}

void ClassPedidoCompra::CompletarItem(const Json& pedido, Json& item) const
{
    const wxString produto = Texto(item, "/produto/id"), fornecedor = Texto(pedido, "/fornecedor/id");
    Preco ultimo, dele;
    if (!produto.empty()) {
        ultimo = UltimoPreco(produto, wxString(), item);
        dele = fornecedor.empty() || ultimo.fornecedor == fornecedor ? ultimo : UltimoPreco(produto, fornecedor, item);
    }
    item["ultimo_preco"] = (ultimo.texto.empty() && !produto.empty() ? wxString("Nenhuma compra efetivada deste produto.") : ultimo.texto).utf8_string();
    item["preco_fornecedor"] = (fornecedor.empty() || ultimo.texto.empty() ? wxString() :
        dele.texto.empty() ? wxString("Nunca foi comprado deste fornecedor.") : dele.texto).utf8_string();
}

// Anda com a data estes dias. Vazia, continua vazia.
static void Adiar(Json& data, const wxDateSpan& dias)
{
    wxDateTime dia;
    if (dia.ParseISODate(TextoDoJson(data))) {
        data = (dia + dias).FormatISODate().utf8_string();
    }
}

ClassPedidoCompra::Json ClassPedidoCompra::Duplicar(ClassCadastro& cadastro, const Json& pedido) const
{
    Json novo = cadastro.Novo();
    for (const char* campo : { "empresa", "fornecedor", "local", "mod_frete", "transportadora", "obs_fornecedor", "rateados", "valores", "financeiro", "itens" }) {
        novo[campo] = pedido.at(campo);
    }
    const wxDateSpan dias = wxDateSpan::Days(ClassParcelas::DiasEntre(Texto(pedido, "/data_pedido"), Texto(novo, "/data_pedido")));
    novo["data_entrega"] = pedido.at("data_entrega");
    Adiar(novo["data_entrega"], dias);
    for (Json& item : novo.at("itens")) {
        item["id"] = nullptr;
        item["quantidade_cancelada"] = nullptr;
        item["quantidade_recebida"] = nullptr;
        item["motivo_cancelamento"] = "";
        Adiar(item["data_entrega"], dias);
        for (Json& entrega : item.at("entregas")) {
            Adiar(entrega["data"], dias);
        }
    }
    Completar(novo);
    return novo;
}

// ---- Conferencias

void ClassPedidoCompra::ConferirItem(const Json& item, const wxString& nome, const wxString& pedido_em) const
{
    const auto falha = [&](const wxString& mensagem) { return CampoException(nome + mensagem, "/itens"); };
    ClassCompra(database).ConferirQuantidade(item, nome);
    for (const char* campo : { "/valor_unitario", "/valor_total" }) {
        if (Numero(item, campo).Sinal() < 0) {
            throw falha(L"o valor não pode ser menor que zero.");
        }
    }
    for (const ClassRateio::Valor& valor : Rateio().Valores()) {
        if (Decimal::DoJson(item.at(valor.no_item)).Sinal() < 0) {
            throw falha(L"o desconto, o frete, os impostos e as outras despesas não podem ser menores que zero.");
        }
    }
    if (Numero(item, "/quantidade") < Numero(item, "/quantidade_cancelada")) {
        throw falha(L"a quantidade não pode ser menor que a cancelada, que é " + FormatarNumero(Numero(item, "/quantidade_cancelada").Texto(0), 0) +
            L". Use antes Mais > Reabrir.");
    }
    if (Numero(item, "/desconto") > Numero(item, "/valor_total")) {
        throw falha(L"o desconto é maior que o valor.");
    }
    const wxString data = Texto(item, "/data_entrega");
    if (!data.empty() && data < pedido_em) {
        throw falha(L"a entrega não pode ser antes do dia do pedido.");
    }
    Decimal soma;
    for (const Json& entrega : item.at("entregas")) {
        if (Texto(entrega, "/data").empty()) {
            throw falha(L"preencha o dia de todas as entregas programadas.");
        }
        if (Numero(entrega, "/quantidade").Sinal() <= 0) {
            throw falha(L"a quantidade de cada entrega programada precisa ser maior que zero.");
        }
        soma += Numero(entrega, "/quantidade");
    }
    if (!item.at("entregas").empty() && soma != Numero(item, "/quantidade")) {
        throw falha(wxString::Format(L"a soma das entregas programadas é %s, e precisa ser igual à quantidade do item, que é %s.",
            FormatarNumero(soma.Texto(0), 0), FormatarNumero(Numero(item, "/quantidade").Texto(0), 0)));
    }
}

void ClassPedidoCompra::Conferir(const Json& pedido) const
{
    const wxString pedido_em = Texto(pedido, "/data_pedido"), entrega = Texto(pedido, "/data_entrega");
    if (pedido_em > wxString(wxDateTime::Today().FormatISODate())) {
        throw CampoException(L"O dia do pedido não pode ser depois de hoje.", "/data_pedido");
    }
    if (!entrega.empty() && entrega < pedido_em) {
        throw CampoException(L"A entrega não pode ser antes do dia do pedido.", "/data_entrega");
    }
    const ClassCompra compra(database);
    compra.ConferirLocal(pedido.at("local"), Texto(pedido, "/empresa/id"), L"Cabeçalho: ", "/local");
    const Json& itens = pedido.at("itens");
    for (size_t i = 0; i < itens.size(); i++) {
        ConferirItem(itens[i], ClassCompra::NomeDoItem(itens[i], i), pedido_em);
    }
    compra.ConferirLigacoes(itens);
    Rateio().Conferir(pedido);
    const wxString condicao = Texto(pedido, "/financeiro/condicao_pagamento/id");
    if (!condicao.empty() && ClassParcelas::Ler(database, condicao).tipo == "V") {
        throw CampoException(L"Esta condição de pagamento é só de venda. Escolha outra.", "/financeiro/condicao_pagamento");
    }
    ClassFinanceiro(database).ConferirPlano(Texto(pedido, "/financeiro/plano_contas/id"), "/financeiro/plano_contas");
}

// ---- Anexos

wxString ClassPedidoCompra::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

DataSet ClassPedidoCompra::Anexos(const wxString& pedido) const
{
    DataSet dados = database.Execute("SELECT a.id, a.nome, a.tamanho, u.nome AS usuario, a.ts_insert FROM pedido_compra_anexo a LEFT JOIN usuario u ON u.id = a.u_insert "
        "WHERE a.u_delete IS NULL AND a.id_pedido_compra = " + database.Escapar(pedido) + " ORDER BY a.id");
    if (dados.colunas.empty()) {
        return dados;
    }
    const wxString titulos[] = { L"Código", "Arquivo", "Tamanho", L"Incluído por", L"Incluído em" };
    for (size_t i = 0; i < dados.colunas.size(); i++) {
        dados.colunas[i].titulo = titulos[i];
    }
    for (std::vector<wxString>& linha : dados.linhas) {
        double tamanho = 0;
        linha[2].ToCDouble(&tamanho);
        linha[2] = tamanho < 1024 * 1024 ? wxString::Format("%d KB", std::max(1, static_cast<int>(tamanho / 1024 + 0.5))) :
            FormatarNumero(wxString::FromCDouble(tamanho / 1024 / 1024, 1), 1) + " MB";
        linha[4] = DataNaTela(Json(linha[4].Left(10).utf8_string())) + linha[4].Mid(10, 6);
    }
    return dados;
}

int ClassPedidoCompra::QuantosAnexos(const wxString& pedido) const
{
    return wxAtoi(database.Execute("SELECT COUNT(*) FROM pedido_compra_anexo WHERE u_delete IS NULL AND id_pedido_compra = " + database.Escapar(pedido)).linhas.at(0).at(0));
}

void ClassPedidoCompra::ConferirAnexo(const wxString& pedido, const wxString& nome, size_t tamanho, const wxString& hash)
{
    const wxString deste = "id_pedido_compra = " + database.Escapar(pedido) + wxString::Format(" AND tamanho = %zu", tamanho);
    // Os de antes da coluna hash: so os do mesmo tamanho podem ser iguais.
    for (const std::vector<wxString>& linha : database.Execute("SELECT id FROM pedido_compra_anexo WHERE hash IS NULL AND " + deste).linhas) {
        const wxString id = database.Escapar(linha[0]);
        const wxString conteudo = database.Execute("SELECT HEX(arquivo) FROM pedido_compra_anexo WHERE id = " + id).linhas.at(0).at(0);
        database.Execute("UPDATE pedido_compra_anexo SET hash = " + database.Escapar(HashArquivo(DeHexadecimal(conteudo))) + " WHERE id = " + id);
    }
    const DataSet igual = database.Execute("SELECT a.id, a.nome, a.ts_delete, u.nome FROM pedido_compra_anexo a LEFT JOIN usuario u ON u.id = a.u_delete "
        "WHERE a.hash = " + database.Escapar(hash) + " AND a." + deste + " ORDER BY a.ts_delete IS NOT NULL, a.id DESC LIMIT 1");
    if (igual.linhas.empty()) {
        return;
    }
    const std::vector<wxString>& anexo = igual.linhas[0];
    const wxString com_nome = anexo[1] == nome ? wxString() : wxString::Format(L", com o nome \"%s\"", anexo[1]);
    if (anexo[2].empty()) {
        throw ERPException(wxString::Format(L"O arquivo \"%s\" já está neste pedido%s.", nome, com_nome));
    }
    throw ExcluidoException(wxString::Format(L"O arquivo \"%s\" já esteve neste pedido%s. Ele foi excluído%s em %s.", nome, com_nome,
        anexo[3].empty() ? wxString() : " por " + anexo[3], DataNaTela(Json(anexo[2].Left(10).utf8_string())) + anexo[2].Mid(10, 6)), std::string(), anexo[0]);
}

void ClassPedidoCompra::IncluirAnexo(const wxString& pedido, const wxString& arquivo)
{
    const wxString conteudo = LerArquivoHex(arquivo, MAXIMO_ANEXO), nome = wxFileName(arquivo).GetFullName();
    if (nome.length() > 200) {
        throw ERPException(wxString::Format(L"O nome do arquivo \"%s\" é grande demais. O máximo é de 200 letras.", nome));
    }
    const wxString hash = HashArquivo(DeHexadecimal(conteudo));
    ConferirAnexo(pedido, nome, conteudo.length() / 2, hash);
    if (database.Tipo() == TipoBanco::MySQL) { // o comando vai com o dobro do tamanho, em hexadecimal
        double maximo = 0;
        database.Execute("SELECT @@max_allowed_packet").linhas.at(0).at(0).ToCDouble(&maximo);
        if (conteudo.length() + 2048.0 > maximo) {
            throw ERPException(wxString::Format(L"O servidor do banco só aceita arquivos de até %d KB, e \"%s\" tem mais que isso. Para aceitar maiores, aumente o max_allowed_packet do MySQL.",
                static_cast<int>((maximo - 2048) / 2048), nome));
        }
    }
    database.Execute("INSERT INTO pedido_compra_anexo(id_pedido_compra, nome, tamanho, hash, arquivo, u_insert, ts_insert) VALUES(" + database.Escapar(pedido) + ", " +
        database.Escapar(nome) + wxString::Format(", %zu, ", conteudo.length() / 2) + database.Escapar(hash) + ", X'" + conteudo + "', " + SqlUsuario() + ", " + database.SqlAgora() + ")");
}

ClassPedidoCompra::Anexo ClassPedidoCompra::LerAnexo(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT nome, HEX(arquivo) FROM pedido_compra_anexo WHERE u_delete IS NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"Este anexo foi excluído por outra pessoa.");
    }
    return { dados.linhas[0][0], DeHexadecimal(dados.linhas[0][1]) };
}

void ClassPedidoCompra::RestaurarAnexo(const wxString& id)
{
    database.Execute("UPDATE pedido_compra_anexo SET u_delete = NULL, ts_delete = NULL, u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() +
        " WHERE u_delete IS NOT NULL AND id = " + database.Escapar(id));
}

void ClassPedidoCompra::ExcluirAnexo(const wxString& id)
{
    database.Execute("UPDATE pedido_compra_anexo SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE u_delete IS NULL AND id = " +
        database.Escapar(id));
}
