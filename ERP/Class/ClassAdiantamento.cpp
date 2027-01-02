#include "ClassAdiantamento.h"
#include "ClassFinanceiro.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <algorithm>
#include <numeric>

using Json = ClassAdiantamento::Json;

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

static Decimal LerDecimal(const wxString& texto)
{
    Decimal valor;
    Decimal::Ler(texto, valor); // vazio e zero
    return valor.Arredondar(2);
}

static wxString Hoje(void)
{
    return wxDateTime::Today().FormatISODate();
}

static wxString Dia(const wxString& iso)
{
    return iso.empty() ? wxString() : DataNaTela(Json(iso.Left(10).utf8_string()));
}

wxString ClassAdiantamento::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

bool ClassAdiantamento::Pode(void) const
{
    return ClassUsuario(database).Pode("lancar_adiantamento");
}

// ---- Saldo

ClassAdiantamento::Saldo ClassAdiantamento::Ler(const wxString& pedido) const
{
    const auto soma = [](const wxString& condicao, const char* sinal) { return "SUM(CASE WHEN " + condicao + " THEN " + sinal + "valor ELSE 0 END)"; };
    const DataSet dados = database.Execute("SELECT " + soma("tipo = 'P' AND data_pagto IS NULL", "-") + ", " + soma("tipo = 'P' AND data_pagto IS NOT NULL", "-") + ", " +
        soma("tipo = 'B'", "") + ", " + soma("tipo = 'R'", "") + " FROM movimento_financeiro WHERE u_delete IS NULL AND id_pedido_compra = " +
        database.Escapar(pedido));
    const std::vector<wxString>& linha = dados.linhas.at(0);
    return { LerDecimal(linha[0]), LerDecimal(linha[1]), LerDecimal(linha[2]), LerDecimal(linha[3]) };
}

Decimal ClassAdiantamento::Total(const Json& pedido)
{
    const Json vigente = ClassPedidoCompra::Vigente(pedido);
    return TextoDoJson(pedido.at("situacao")) == "C" ? Decimal() : Decimal::DoJson(vigente.at("valores").at("v_total"));
}

DataSet ClassAdiantamento::Listar(const wxString& pedido) const
{
    DataSet dados;
    dados.colunas = { { "id", true, L"Código" }, { "o_que", false, L"O que é" }, { "vencimento", false, "Vencimento" }, { "baixa", false, "Baixa" }, { "valor", true, "Valor" },
        { "situacao", false, L"Situação" } };
    for (const auto& linha : database.Execute("SELECT id, tipo, data_vencimento, data_pagto, ABS(valor), id_compra FROM movimento_financeiro WHERE u_delete IS NULL AND "
            "id_pedido_compra = " + database.Escapar(pedido) + " ORDER BY id").linhas) {
        const bool usado = linha[1] == "B", receber = linha[1] == "R";
        dados.linhas.push_back({ linha[0], usado ? "Usado na compra " + linha[5] : receber ? wxString(L"A receber do fornecedor") : wxString("Adiantamento"),
            usado ? wxString() : Dia(linha[2]), Dia(linha[3]), Dinheiro(LerDecimal(linha[4])),
            usado ? wxString("Usado") : linha[3].empty() ? wxString("Em aberto") : receber ? wxString("Recebido") : wxString("Pago") });
    }
    return dados;
}

// ---- No pedido

// Antes de ler: quem chegar depois espera.
void ClassAdiantamento::Prender(const wxString& pedido)
{
    database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id = " + database.Escapar(pedido));
}

wxString ClassAdiantamento::Plano(const wxString& pedido) const
{
    const DataSet dados = database.Execute("SELECT id_plano_contas FROM movimento_financeiro WHERE u_delete IS NULL AND id_plano_contas IS NOT NULL AND id_pedido_compra = " +
        database.Escapar(pedido) + " ORDER BY id LIMIT 1");
    const wxString plano = dados.linhas.empty() ? ClassFinanceiro(database).PlanoDoAjuste("AF") : dados.linhas[0][0];
    if (plano.empty()) {
        throw ERPException(L"Nenhuma conta do plano de contas está marcada para os adiantamentos. No plano de contas, escolha uma que não entra no resultado, como as do ativo, e marque "
            L"\"Adiantamentos a fornecedores\" no campo Usar para.");
    }
    return plano;
}

wxString ClassAdiantamento::Incluir(const wxString& pedido, const char* tipo, const Decimal& valor, const wxString& vencimento, const wxString& historico)
{
    if (valor.Sinal() == 0 || valor != valor.Arredondar(2)) {
        throw ERPException(L"Preencha o valor, com até 2 casas depois da vírgula.");
    }
    if (vencimento.empty()) {
        throw ERPException(L"Preencha o vencimento.");
    }
    const wxString hoje = Hoje();
    if (vencimento < hoje) { // em ISO, a ordem do texto e a das datas
        throw ERPException(L"O vencimento não pode ser antes de hoje.");
    }
    database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, data_vencimento, data_prevista, id_empresa, id_pessoa, id_forma_pagamento, id_plano_contas, "
        "documento, historico, id_pedido_compra, u_insert, ts_insert) SELECT " + database.Escapar(wxString(tipo)) + ", " + valor.Texto(2) + ", " + database.Escapar(hoje) + ", " +
        database.Escapar(vencimento) + ", " + database.Escapar(ClassFinanceiro(database).ProximoDiaUtil(vencimento)) + ", id_empresa, id_fornecedor, " +
        (valor.Sinal() < 0 ? "id_forma_pagamento" : "NULL") + ", " + Plano(pedido) + ", id, " + database.Escapar(historico.Left(255)) + ", id, " + SqlUsuario() + ", " +
        database.SqlAgora() + " FROM pedido_compra WHERE id = " + database.Escapar(pedido));
    return wxString::Format("%lld", database.UltimoId());
}

void ClassAdiantamento::ConferirLancar(const Json& pedido) const
{
    const wxString situacao = TextoDoJson(pedido.at("situacao"));
    if (situacao != "E" && situacao != "P") {
        throw ERPException(situacao == "D" ? L"Envie o pedido antes: o adiantamento só pode ser lançado em um pedido que o fornecedor já recebeu." :
            situacao == "C" ? L"Este pedido está cancelado." : L"Este pedido já foi todo recebido. Não há mais o que adiantar.");
    }
    Plano(TextoDoJson(pedido.at("id")));
}

wxString ClassAdiantamento::Lancar(const wxString& pedido, const Decimal& valor, const wxString& vencimento)
{
    Transacao transacao(database);
    Prender(pedido);
    const Json atual = ClassCadastro("pedido_compra", database).Ler(pedido);
    ConferirLancar(atual);
    if (valor.Sinal() <= 0) {
        throw ERPException(L"O adiantamento precisa ser maior que zero.");
    }
    const Decimal cabe = Total(atual) - Ler(pedido).Lancado();
    if (valor > cabe) {
        throw ERPException(cabe.Sinal() > 0 ? wxString::Format(L"A soma dos adiantamentos não pode passar do total do pedido, que é R$ %s. Dá para lançar até R$ %s.",
            Dinheiro(Total(atual)), Dinheiro(cabe)) : wxString(L"Os adiantamentos deste pedido já chegaram ao total dele."));
    }
    const wxString id = Incluir(pedido, "P", -valor, vencimento, "Adiantamento do pedido de compra " + pedido + ", de " + TextoDoJson(atual.at("fornecedor").at("nome")));
    transacao.Confirmar();
    return id;
}

wxString ClassAdiantamento::Cobrar(const wxString& pedido, const Decimal& valor, const wxString& vencimento)
{
    Transacao transacao(database);
    Prender(pedido);
    const Decimal disponivel = Ler(pedido).Disponivel();
    if (valor.Sinal() <= 0) {
        throw ERPException(L"O valor precisa ser maior que zero.");
    }
    if (valor > disponivel) {
        throw ERPException(wxString::Format(L"O adiantamento pago e ainda não usado deste pedido é R$ %s.", Dinheiro(disponivel)));
    }
    const wxString id = Incluir(pedido, "R", valor, vencimento, L"Devolução do adiantamento do pedido de compra " + pedido);
    transacao.Confirmar();
    return id;
}

void ClassAdiantamento::Excluir(const wxString& conta)
{
    Transacao transacao(database);
    PrenderPedidos({ conta });
    const wxString onde = " WHERE u_delete IS NULL AND data_pagto IS NULL AND tipo IN ('P', 'R') AND id_pedido_compra IS NOT NULL AND id = " + database.Escapar(conta);
    if (database.Execute("SELECT 1 FROM movimento_financeiro" + onde).linhas.empty()) {
        throw ERPException(L"Só o que está em aberto pode ser excluído. Para desfazer um pagamento, estorne no botão Baixas da conta. Para desfazer um uso, estorne a compra.");
    }
    database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + onde);
    transacao.Confirmar();
}

// ---- Quando o pedido muda

void ClassAdiantamento::ConferirTotal(const wxString& pedido) const
{
    const Decimal lancado = Ler(pedido).Lancado();
    if (lancado.Sinal() == 0) {
        return;
    }
    const Decimal total = Total(ClassCadastro("pedido_compra", database).Ler(pedido));
    if (lancado > total) {
        throw ERPException(wxString::Format(L"O pedido ficaria com o total de R$ %s, e os adiantamentos dele somam R$ %s. Antes, em Mais > Adiantamento, exclua o que está em aberto ou cobre do "
            L"fornecedor o que não vai ser usado.", Dinheiro(total), Dinheiro(lancado)));
    }
}

wxString ClassAdiantamento::Encerrar(const wxString& pedido)
{
    const Saldo saldo = Ler(pedido);
    wxString texto;
    if (saldo.aberto.Sinal() > 0) {
        database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() +
            " WHERE u_delete IS NULL AND data_pagto IS NULL AND tipo = 'P' AND id_pedido_compra = " + database.Escapar(pedido));
        texto = wxString::Format(L"O adiantamento de R$ %s, que estava em aberto, foi excluído.", Dinheiro(saldo.aberto));
    }
    if (saldo.Disponivel().Sinal() > 0) {
        const wxString conta = Incluir(pedido, "R", saldo.Disponivel(), Hoje(), L"Devolução do adiantamento do pedido de compra " + pedido);
        texto += wxString(texto.empty() ? "" : "\n\n") + wxString::Format(L"O adiantamento pago e não usado, de R$ %s, virou a conta a receber %s, do fornecedor.",
            Dinheiro(saldo.Disponivel()), conta);
    }
    return texto;
}

wxString ClassAdiantamento::Retomar(const wxString& pedido)
{
    const wxString onde = " WHERE u_delete IS NULL AND data_pagto IS NULL AND tipo = 'R' AND id_pedido_compra = " + database.Escapar(pedido);
    const Decimal valor = LerDecimal(database.Execute("SELECT SUM(valor) FROM movimento_financeiro" + onde).linhas.at(0)[0]);
    if (valor.Sinal() == 0) {
        return wxString();
    }
    database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + onde);
    return wxString::Format(L"O adiantamento de R$ %s, que o fornecedor ia devolver, voltou a ficar disponível para as entradas do pedido.", Dinheiro(valor));
}

// ---- Na compra

std::vector<ClassAdiantamento::DoPedido> ClassAdiantamento::DosItens(const std::vector<wxString>& itens) const
{
    std::vector<DoPedido> pedidos;
    wxString lista;
    for (const wxString& item : itens) {
        lista += (lista.empty() ? "" : ", ") + database.Escapar(item);
    }
    if (lista.empty()) {
        return pedidos;
    }
    for (const auto& linha : database.Execute("SELECT DISTINCT id_pedido_compra FROM pedido_compra_item WHERE id IN (" + lista + ") ORDER BY id_pedido_compra").linhas) {
        const Saldo saldo = Ler(linha[0]);
        if (saldo.Disponivel().Sinal() > 0 || saldo.aberto.Sinal() > 0) {
            pedidos.push_back({ linha[0], saldo.Disponivel(), saldo.aberto });
        }
    }
    return pedidos;
}

Decimal ClassAdiantamento::Disponivel(const std::vector<DoPedido>& pedidos)
{
    return std::accumulate(pedidos.begin(), pedidos.end(), Decimal(), [](const Decimal& soma, const DoPedido& pedido) { return soma + pedido.disponivel; });
}

std::vector<Decimal> ClassAdiantamento::Sugerir(const std::vector<ClassParcelas::Parcela>& parcelas, const Decimal& disponivel)
{
    std::vector<size_t> ordem(parcelas.size());
    std::iota(ordem.begin(), ordem.end(), 0);
    std::stable_sort(ordem.begin(), ordem.end(), [&](size_t a, size_t b) { return parcelas[a].vencimento < parcelas[b].vencimento; });
    std::vector<Decimal> usos(parcelas.size());
    Decimal resta = disponivel;
    for (const size_t i : ordem) {
        usos[i] = resta < parcelas[i].valor ? resta : parcelas[i].valor;
        resta = resta - usos[i];
    }
    return usos;
}

void ClassAdiantamento::Usar(const wxString& compra, const wxString& data, const std::vector<wxString>& contas, const std::vector<Decimal>& usos, const std::vector<DoPedido>& pedidos)
{
    std::vector<DoPedido> restam = pedidos;
    ClassFinanceiro financeiro(database);
    for (size_t i = 0; i < usos.size(); i++) {
        Decimal falta = usos[i];
        if (falta.Sinal() == 0) {
            continue;
        }
        wxString numeros;
        std::vector<std::pair<wxString, Decimal>> partes; // quanto de cada pedido, do mais antigo para o mais novo
        for (DoPedido& pedido : restam) {
            const Decimal parte = pedido.disponivel < falta ? pedido.disponivel : falta;
            if (parte.Sinal() > 0) {
                partes.push_back({ pedido.pedido, parte });
                numeros += (numeros.empty() ? "" : ", ") + pedido.pedido;
                pedido.disponivel = pedido.disponivel - parte;
                falta = falta - parte;
            }
        }
        if (falta.Sinal() != 0) {
            throw ERPException(wxString::Format(L"O adiantamento disponível é R$ %s, e a soma do que você quer usar passa dele.", Dinheiro(Disponivel(pedidos))));
        }
        const wxString pago = financeiro.Abater(contas.at(i), usos[i], data, "Adiantamento do pedido de compra " + numeros);
        const wxString dia = database.Escapar(data);
        for (const auto& parte : partes) {
            database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, data_vencimento, data_prevista, data_pagto, id_titulo, id_empresa, id_pessoa, id_plano_contas, "
                "documento, historico, id_compra, id_pedido_compra, u_insert, ts_insert) SELECT 'B', " + parte.second.Texto(2) + ", " + dia + ", " + dia + ", " + dia + ", " + dia +
                ", id, id_empresa, id_pessoa, " + Plano(parte.first) + ", documento, " + database.Escapar("Uso do adiantamento do pedido de compra " + parte.first + " na compra " + compra) +
                ", " + database.Escapar(compra) + ", " + database.Escapar(parte.first) + ", " + SqlUsuario() + ", " + database.SqlAgora() + " FROM movimento_financeiro WHERE id = " +
                database.Escapar(pago));
        }
    }
}

// ---- Estornar um pagamento

void ClassAdiantamento::PrenderPedidos(const std::vector<wxString>& contas)
{
    for (const wxString& conta : contas) {
        database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id = (SELECT id_pedido_compra FROM movimento_financeiro WHERE id = " + database.Escapar(conta) + ")");
    }
}

void ClassAdiantamento::ConferirEstorno(const wxString& pagamento) const
{
    const wxString id = database.Escapar(pagamento);
    const DataSet usado = database.Execute("SELECT id_pedido_compra, id_compra FROM movimento_financeiro WHERE u_delete IS NULL AND tipo = 'B' AND id_titulo = " + id + " ORDER BY id LIMIT 1");
    if (!usado.linhas.empty()) {
        throw ERPException(wxString::Format(L"Esta parte foi paga com o adiantamento do pedido de compra %s, e não com dinheiro. Para desfazer, estorne a compra %s, em Operações > Compras.",
            usado.linhas[0][0], usado.linhas[0][1]));
    }
    const DataSet dados = database.Execute("SELECT id_pedido_compra, -valor FROM movimento_financeiro WHERE tipo = 'P' AND id_pedido_compra IS NOT NULL AND id = " + id);
    if (dados.linhas.empty()) {
        return;
    }
    const wxString pedido = dados.linhas[0][0];
    if (!(LerDecimal(dados.linhas[0][1]) > Ler(pedido).Disponivel())) {
        return;
    }
    const DataSet onde = database.Execute("SELECT tipo, id_compra, id FROM movimento_financeiro WHERE u_delete IS NULL AND tipo IN ('B', 'R') AND id_pedido_compra = " +
        database.Escapar(pedido) + " ORDER BY id DESC LIMIT 1");
    throw ERPException(onde.linhas.at(0)[0] == "B" ? wxString::Format(L"Este adiantamento do pedido de compra %s já foi usado na compra %s. Estorne antes a compra, em Operações > Compras.",
        pedido, onde.linhas[0][1]) : wxString::Format(L"O valor deste adiantamento já está na conta a receber %s, para o fornecedor devolver. Exclua antes essa conta, em Mais > Adiantamento do "
        L"pedido de compra %s.", onde.linhas[0][2], pedido));
}
