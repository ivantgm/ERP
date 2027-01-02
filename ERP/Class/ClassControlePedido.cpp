#include "ClassControlePedido.h"
#include "ClassAdiantamento.h"
#include "ClassRecebimentoPedido.h"
#include "LeitorNFe.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <algorithm>
#include <map>

using Json = ClassControlePedido::Json;
using Caminho = Json::json_pointer;

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

wxString ClassControlePedido::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

// ---- Apoio

wxString ClassControlePedido::Situacao(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT situacao FROM pedido_compra WHERE u_delete IS NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"Este pedido foi excluído por outra pessoa.");
    }
    return dados.linhas[0][0];
}

void ClassControlePedido::ConferirMesmo(const Json& lido) const
{
    const wxString id = Texto(lido, "/id");
    const DataSet dados = database.Execute("SELECT situacao, revisao, revisao_enviada, data_confirmacao, numero_fornecedor FROM pedido_compra WHERE u_delete IS NULL AND id = " +
        database.Escapar(id));
    const char* const campos[] = { "/situacao", "/envio/revisao", "/envio/revisao_enviada", "/envio/data_confirmacao", "/envio/numero_fornecedor" };
    for (size_t i = 0; i < std::size(campos); i++) {
        if (dados.linhas.empty() || (i == 3 ? dados.linhas[0][i].Left(10) : dados.linhas[0][i]) != Texto(lido, campos[i])) {
            throw ERPException(L"Outra pessoa enviou, alterou ou cancelou este pedido enquanto ele estava aberto aqui. Abra o pedido de novo.");
        }
    }
}

wxString ClassControlePedido::Prender(const Json& lido)
{
    const wxString id = Texto(lido, "/id");
    database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id = " + database.Escapar(id));
    ConferirMesmo(lido);
    return id;
}

void ClassControlePedido::Mudar(const wxString& id, const wxString& valores)
{
    database.Execute("UPDATE pedido_compra SET " + valores + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE id = " + database.Escapar(id));
}

void ClassControlePedido::Incluir(const wxString& id, const wxString& tipo, const wxString& texto, const wxString& revisao, const wxString& arquivo, const std::string& conteudo)
{
    const auto ou_nulo = [this](const wxString& valor) { return valor.empty() ? wxString("NULL") : database.Escapar(valor); };
    database.Execute("INSERT INTO pedido_compra_evento(id_pedido_compra, tipo, revisao, texto, nome_arquivo, arquivo, u_insert, ts_insert) SELECT id, " +
        database.Escapar(tipo) + ", " + (revisao.empty() ? wxString("revisao") : database.Escapar(revisao)) + ", " + ou_nulo(texto) + ", " + ou_nulo(arquivo) + ", " + (conteudo.empty() ? wxString("NULL") : "X'" +
            ParaHexadecimal(conteudo) + "'") + ", " + SqlUsuario() + ", " + database.SqlAgora() + " FROM pedido_compra WHERE id = " + database.Escapar(id));
}

wxString ClassControlePedido::Aviso(const Json& pedido)
{
    const wxString revisao = Texto(pedido, "/envio/revisao");
    if (Texto(pedido, "/situacao") == "D" || revisao == Texto(pedido, "/envio/revisao_enviada")) {
        return wxString();
    }
    return Texto(pedido, "/situacao") == "C" ? wxString(L"O fornecedor ainda não foi avisado do cancelamento. Use E-mail, ou Mais > Marcar como enviado se você já avisou.") :
        wxString::Format(L"A revisão %s ainda não foi enviada ao fornecedor. Use E-mail, ou Mais > Marcar como enviado se ele já recebeu.", revisao);
}

// ---- Alterar

void ClassControlePedido::ConferirAlterar(const wxString& id) const
{
    const wxString situacao = Situacao(id);
    if (situacao == "C") {
        throw ERPException(L"Este pedido está cancelado, e não pode ser alterado. Para voltar a usar, clique em Mais > Reabrir.");
    }
    if (situacao == "R") {
        throw ERPException(L"Este pedido já foi recebido, e não pode ser alterado.");
    }
}

void ClassControlePedido::ConferirExcluir(const wxString& id) const
{
    if (Situacao(id) != "D") {
        throw ERPException(L"Só um pedido em digitação pode ser excluído. Este já foi enviado: para desistir dele, use Mais > Cancelar.");
    }
}

// O que o fornecedor recebe, para comparar. O resto, como a observacao interna e o plano de contas, e so da empresa.
static Json Vista(const Json& pedido)
{
    Json vista;
    for (const char* campo : { "/data_pedido", "/data_entrega", "/id_comprador", "/empresa/id", "/fornecedor/id", "/local/id", "/mod_frete", "/transportadora/id", "/obs_fornecedor",
            "/valores", "/financeiro/forma_pagamento/id", "/financeiro/condicao_pagamento/id" }) {
        vista[campo] = pedido.at(Caminho(campo));
    }
    std::vector<Json> itens;
    for (const Json& item : pedido.at("itens")) {
        Json visto;
        for (const char* campo : { "posicao", "codigo_fornecedor", "descricao", "unidade", "quantidade", "valor_unitario", "valor_total", "data_entrega", "desconto", "frete", "seguro",
                "outras", "v_ipi", "v_st", "observacao", "entregas", "quantidade_cancelada" }) {
            visto[campo] = item.at(campo);
        }
        itens.push_back(visto);
    }
    std::stable_sort(itens.begin(), itens.end(), [](const Json& um, const Json& outro) { return Numero(um, "/posicao") < Numero(outro, "/posicao"); });
    vista["itens"] = itens;
    return vista;
}

bool ClassControlePedido::Revisar(const Json& antes, const Json& gravado)
{
    if (Texto(gravado, "/situacao") == "D" || Vista(antes) == Vista(gravado)) {
        return false;
    }
    const wxString id = Texto(gravado, "/id");
    Mudar(id, "revisao = revisao + 1, data_confirmacao = NULL"); // o fornecedor confirmou a outra
    const Decimal total = Numero(gravado, "/valores/v_total"), era = Numero(antes, "/valores/v_total");
    Incluir(id, "R", (era == total ? wxString(L"O total continua em R$ ") : "Total: de R$ " + LeitorNFe::Mostrar(era) + " para R$ ") + LeitorNFe::Mostrar(total));
    return true;
}

// ---- Enviar

void ClassControlePedido::ConferirEnvio(const Json& pedido) const
{
    const Json& itens = pedido.at("itens");
    if (itens.empty()) {
        throw ERPException(L"Inclua os itens antes de enviar o pedido.");
    }
    for (size_t i = 0; i < itens.size(); i++) {
        if (Texto(itens[i], "/produto/id").empty()) {
            throw ERPException(ClassCompra::NomeDoItem(itens[i], i) + L"escolha o produto antes de enviar. Sem ele, a mercadoria não pode entrar no estoque.");
        }
    }
}

std::vector<wxString> ClassControlePedido::Faltas(const Json& pedido)
{
    std::vector<wxString> faltas;
    if (Texto(pedido, "/situacao") == "C") {
        return faltas;
    }
    size_t sem_preco = 0, sem_entrega = 0;
    for (const Json& item : pedido.at("itens")) {
        sem_preco += Numero(item, "/valor_total").Sinal() == 0;
        sem_entrega += Texto(item, "/data_entrega").empty() && Texto(pedido, "/data_entrega").empty();
    }
    if (sem_preco > 0) {
        faltas.push_back(sem_preco == 1 ? wxString(L"1 item está sem preço.") : wxString::Format(L"%zu itens estão sem preço.", sem_preco));
    }
    if (sem_entrega > 0) {
        faltas.push_back(L"Não há um dia de entrega.");
    }
    if (Texto(pedido, "/financeiro/condicao_pagamento/id").empty()) {
        faltas.push_back(L"Não há uma condição de pagamento.");
    }
    return faltas;
}

void ClassControlePedido::RegistrarEnvio(const Json& pedido, const wxString& texto, const wxString& arquivo, const std::string& pdf)
{
    Transacao transacao(database);
    const wxString id = Texto(pedido, "/id");
    database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id = " + database.Escapar(id));
    const Json atual = ClassCadastro("pedido_compra", database).Ler(id);
    // Ja foi: registra mesmo se alguem mudou o pedido enquanto isso, e o que ele mudou fica por enviar.
    const wxString enviada = Texto(pedido, "/envio/revisao");
    const bool mudou = enviada == Texto(atual, "/envio/revisao") && Vista(pedido) != Vista(atual);
    Mudar(id, "revisao_enviada = " + enviada + (mudou ? ", revisao = revisao + 1" : "") + (Texto(atual, "/situacao") == "D" ? ", situacao = 'E'" : ""));
    Incluir(id, "E", texto, enviada, arquivo, pdf);
    transacao.Confirmar();
}

void ClassControlePedido::ConferirConfirmar(const wxString& id) const
{
    const wxString situacao = Situacao(id);
    if (situacao != "E" && situacao != "P") {
        throw ERPException(situacao == "D" ? L"Envie o pedido antes: o fornecedor ainda não recebeu." : L"Este pedido já está encerrado.");
    }
}

static wxString DiaOu(const wxString& iso, const wxString& vazio)
{
    return iso.empty() ? vazio : LeitorNFe::Data(iso); // fica gravada: nao depende do formato do computador
}

void ClassControlePedido::Confirmar(const Json& lido, const Confirmacao& confirmacao)
{
    if (confirmacao.data.empty()) {
        throw ERPException(L"Preencha o dia da resposta do fornecedor.");
    }
    if (confirmacao.data > wxString(wxDateTime::Today().FormatISODate())) {
        throw ERPException(L"O dia da resposta não pode ser depois de hoje.");
    }
    const wxString pedido_em = Texto(lido, "/data_pedido"), antes = Texto(lido, "/data_entrega");
    if (confirmacao.data < pedido_em) {
        throw ERPException(L"O dia da resposta não pode ser antes do dia do pedido.");
    }
    if (!confirmacao.entrega.empty() && confirmacao.entrega < pedido_em) {
        throw ERPException(L"A entrega não pode ser antes do dia do pedido.");
    }
    if (confirmacao.numero.length() > 60) {
        throw ERPException(L"O número do pedido no fornecedor pode ter até 60 letras.");
    }
    const auto ou_nulo = [this](const wxString& valor) { return valor.empty() ? wxString("NULL") : database.Escapar(valor); };
    wxString texto = "Resposta em " + DiaOu(confirmacao.data, "");
    if (!confirmacao.numero.empty()) {
        texto += L". Número no fornecedor: " + confirmacao.numero;
    }
    if (confirmacao.entrega != antes) {
        texto += ". Entrega: de " + DiaOu(antes, "sem data") + " para " + DiaOu(confirmacao.entrega, "sem data");
    }
    Transacao transacao(database);
    const wxString id = Prender(lido);
    ConferirConfirmar(id);
    Mudar(id, "data_confirmacao = " + database.Escapar(confirmacao.data) + ", numero_fornecedor = " + ou_nulo(confirmacao.numero) + ", data_entrega = " +
        ou_nulo(confirmacao.entrega));
    Incluir(id, "F", texto);
    transacao.Confirmar();
}

// ---- Cancelar

void ClassControlePedido::ConferirCancelar(const wxString& id) const
{
    const wxString situacao = Situacao(id);
    if (situacao != "E" && situacao != "P") {
        throw ERPException(situacao == "D" ? L"Este pedido ainda não foi enviado. Se você desistiu dele, use Excluir." : situacao == "C" ? L"Este pedido já está cancelado." :
            L"Este pedido já foi recebido.");
    }
}

using Saldos = std::map<wxString, ClassRecebimentoPedido::Item>;

static Saldos LerSaldos(ClassDatabase& database, const Json& pedido)
{
    Saldos saldos;
    const wxString id = Texto(pedido, "/id");
    if (!id.empty()) {
        for (const ClassRecebimentoPedido::Item& item : ClassRecebimentoPedido(database).Itens(id)) {
            saldos[item.id] = item;
        }
    }
    return saldos;
}

std::vector<size_t> ClassControlePedido::Cancelaveis(const Json& pedido) const
{
    const Saldos saldos = LerSaldos(database, pedido);
    std::vector<size_t> indices;
    const Json& itens = pedido.at("itens");
    for (size_t i = 0; i < itens.size(); i++) {
        const auto saldo = saldos.find(Texto(itens[i], "/id"));
        if (saldo == saldos.end() ? Numero(itens[i], "/quantidade") > Numero(itens[i], "/quantidade_cancelada") : saldo->second.Saldo().Sinal() > 0) {
            indices.push_back(i);
        }
    }
    return indices;
}

// Na unidade do pedido. Se a conta nao fecha em 4 casas, arredonda para cima, para nao sobrar nada.
static Decimal Cancelada(const ClassRecebimentoPedido::Item& item)
{
    const Decimal total = item.pedida - item.recebida;
    Decimal cancelada = (total / item.fator).Arredondar(4);
    if (cancelada * item.fator < total) {
        cancelada += Decimal(1) / Decimal(10000);
    }
    return cancelada;
}

wxString ClassControlePedido::Cancelar(const Json& lido, const std::vector<size_t>& itens, const wxString& digitado)
{
    const wxString motivo = wxString(digitado).Strip(wxString::both);
    if (itens.empty()) {
        throw ERPException(L"Marque o que não vai mais chegar.");
    }
    if (motivo.length() < 3 || motivo.length() > 500) {
        throw ERPException(L"Escreva o motivo do cancelamento, com até 500 letras.");
    }
    Transacao transacao(database);
    const wxString id = Prender(lido);
    ConferirCancelar(id);
    const Saldos saldos = LerSaldos(database, lido);
    for (const size_t indice : itens) {
        const Json& item = lido.at("itens").at(indice);
        if (saldos.at(Texto(item, "/id")).reservada.Sinal() > 0) {
            throw ERPException(ClassCompra::NomeDoItem(item, indice) + wxString::Format(L"está na compra %s, que ainda não foi efetivada. Tire de lá antes, no botão Pedidos da compra, ou "
                L"exclua a compra.", ClassRecebimentoPedido(database).Abertas(id, Texto(item, "/id")).at(0)));
        }
    }
    const bool recebeu = std::any_of(saldos.begin(), saldos.end(), [](const auto& saldo) { return saldo.second.Chegou().Sinal() > 0; });
    if (!recebeu && itens.size() == Cancelaveis(lido).size()) {
        Mudar(id, "situacao = 'C', motivo_cancelamento = " + database.Escapar(motivo) + ", revisao = revisao + 1");
        Incluir(id, "C", "O pedido inteiro. Motivo: " + motivo);
    }
    else {
        wxString nomes;
        for (const size_t indice : itens) {
            const Json& item = lido.at("itens").at(indice);
            const ClassRecebimentoPedido::Item& saldo = saldos.at(Texto(item, "/id"));
            const bool parte = saldo.Chegou().Sinal() > 0; // so o que falta chegar
            database.Execute("UPDATE pedido_compra_item SET quantidade_cancelada = " + (parte ? Cancelada(saldo).Texto(0) : wxString("quantidade")) + ", motivo_cancelamento = " + database.Escapar(motivo) + ", u_edit = " + SqlUsuario() +
                ", ts_edit = " + database.SqlAgora() + " WHERE id = " + database.Escapar(Texto(item, "/id")));
            nomes += (nomes.empty() ? "" : "; ") + Texto(item, "/posicao") + " - " + Texto(item, "/descricao") + (parte ? wxString::Format(" (faltavam %s %s)",
                ClassRecebimentoPedido::Mostrar(saldo.Saldo()), saldo.unidade) : wxString());
        }
        Mudar(id, "revisao = revisao + 1, data_confirmacao = NULL");
        Incluir(id, "C", "Itens: " + nomes + ". Motivo: " + motivo);
        ClassRecebimentoPedido(database).AtualizarSituacao(id);
    }
    ClassAdiantamento adiantamento(database);
    const wxString situacao = Situacao(id);
    wxString texto;
    if (situacao == "C" || situacao == "R") { // nada mais vai chegar
        texto = adiantamento.Encerrar(id);
    }
    else {
        adiantamento.ConferirTotal(id);
    }
    transacao.Confirmar();
    return texto;
}

bool ClassControlePedido::PodeReabrir(const Json& pedido)
{
    const wxString situacao = Texto(pedido, "/situacao");
    const Json& itens = pedido.at("itens");
    return situacao == "C" || ((situacao == "E" || situacao == "P" || situacao == "R") && std::any_of(itens.begin(), itens.end(),
        [](const Json& item) { return Numero(item, "/quantidade_cancelada").Sinal() > 0; }));
}

wxString ClassControlePedido::Reabrir(const Json& lido)
{
    if (!PodeReabrir(lido)) {
        throw ERPException(L"Nada deste pedido está cancelado.");
    }
    Transacao transacao(database);
    const wxString id = Prender(lido);
    if (Texto(lido, "/situacao") == "C") {
        Mudar(id, "situacao = 'E', motivo_cancelamento = NULL, revisao = revisao + 1, data_confirmacao = NULL");
        Incluir(id, "A", "O pedido inteiro");
    }
    else {
        database.Execute("UPDATE pedido_compra_item SET quantidade_cancelada = NULL, motivo_cancelamento = NULL, u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() +
            " WHERE u_delete IS NULL AND quantidade_cancelada > 0 AND id_pedido_compra = " + database.Escapar(id));
        Mudar(id, "revisao = revisao + 1, data_confirmacao = NULL");
        Incluir(id, "A", "Os itens cancelados");
        ClassRecebimentoPedido(database).AtualizarSituacao(id);
    }
    const wxString texto = ClassAdiantamento(database).Retomar(id);
    transacao.Confirmar();
    return texto;
}

// ---- Historico

DataSet ClassControlePedido::Historico(const wxString& id) const
{
    DataSet dados = database.Execute("SELECT e.id, e.ts_insert, u.nome AS usuario, e.tipo, e.revisao, e.texto, e.nome_arquivo FROM pedido_compra_evento e "
        "LEFT JOIN usuario u ON u.id = e.u_insert WHERE e.u_delete IS NULL AND e.id_pedido_compra = " + database.Escapar(id) + " ORDER BY e.id DESC");
    const wxString titulos[] = { L"Código", "Quando", "Quem", "O que aconteceu", L"Revisão", "Detalhes", "PDF" };
    for (size_t i = 0; i < dados.colunas.size(); i++) {
        dados.colunas[i].titulo = titulos[i];
    }
    for (std::vector<wxString>& linha : dados.linhas) {
        linha[1] = DataNaTela(Json(linha[1].Left(10).utf8_string())) + linha[1].Mid(10, 6);
        linha[3] = linha[3] == "E" ? L"Envio" : linha[3] == "R" ? L"Revisão" : linha[3] == "F" ? L"Confirmação do fornecedor" : linha[3] == "C" ? L"Cancelamento" : L"Reabertura";
        linha[5].Replace("\n", "; ");
    }
    return dados;
}

ClassPedidoCompra::Anexo ClassControlePedido::LerEnviado(const wxString& evento) const
{
    const DataSet dados = database.Execute("SELECT nome_arquivo, HEX(arquivo) FROM pedido_compra_evento WHERE arquivo IS NOT NULL AND id = " + database.Escapar(evento));
    if (dados.linhas.empty()) {
        throw ERPException(L"Só o envio tem um PDF guardado. Escolha uma linha de envio.");
    }
    return { dados.linhas[0][0], DeHexadecimal(dados.linhas[0][1]) };
}
