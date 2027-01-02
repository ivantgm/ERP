#include "ClassEfetivacaoCompra.h"
#include "ClassConferenciaCompra.h"
#include "ClassDevolucaoCompra.h"
#include "ClassEstoque.h"
#include "ClassFinanceiro.h"
#include "ClassManifesto.h"
#include "ClassPreco.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <algorithm>

using Json = ClassEfetivacaoCompra::Json;
using Caminho = Json::json_pointer;

static const int CASAS_CUSTO = 2; // do preco de custo do produto
static const int CASAS_ST = 4; // por unidade

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

static wxString Dia(const wxString& iso)
{
    return DataNaTela(Json(iso.Left(10).utf8_string()));
}

// Vazio e zero sao diferentes: sem preco nao e o mesmo que de graca.
static bool MesmoPreco(const wxString& um, const wxString& outro)
{
    Decimal a, b;
    const bool tem_a = Decimal::Ler(um, a), tem_b = Decimal::Ler(outro, b);
    return tem_a == tem_b && a == b;
}

bool ClassEfetivacaoCompra::Preco::operator==(const Preco& outro) const
{
    return produto == outro.produto && MesmoPreco(custo_antes, outro.custo_antes) && MesmoPreco(markup_antes, outro.markup_antes) &&
        MesmoPreco(venda_antes, outro.venda_antes) && MesmoPreco(custo, outro.custo) && MesmoPreco(markup, outro.markup) && MesmoPreco(venda, outro.venda);
}

wxString ClassEfetivacaoCompra::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

wxString ClassEfetivacaoCompra::SqlTexto(const wxString& texto) const
{
    return texto.empty() ? wxString("NULL") : database.Escapar(texto);
}

wxString ClassEfetivacaoCompra::Descricao(const Json& compra) const
{
    const wxString numero = Texto(compra, "/numero");
    return "Compra " + Texto(compra, "/id") + (numero.empty() ? wxString() : ", nota " + numero) + ", de " + Texto(compra, "/fornecedor/nome");
}

// Antes de ler: quem chegar depois espera, e le o que este gravou.
void ClassEfetivacaoCompra::Prender(const wxString& id)
{
    const wxString compra = database.Escapar(id);
    database.Execute("UPDATE compra SET u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE id = " + compra);
    database.Execute("UPDATE produto SET ts_edit = ts_edit WHERE id IN (SELECT id_produto FROM compra_item WHERE id_compra = " + compra + ")");
    database.Execute("UPDATE movimento_financeiro SET ts_edit = ts_edit WHERE id_compra = " + compra);
    ClassRecebimentoPedido(database).Prender(id);
}

// ---- Previa

ClassEfetivacaoCompra::Lote ClassEfetivacaoCompra::Resolver(const wxString& produto, const Json& lote, const wxString& nome, Previa& previa) const
{
    const wxString numero = Texto(lote, "/lote"), fabricacao = Texto(lote, "/fabricacao"), validade = Texto(lote, "/validade");
    const wxString igual = numero.empty() ? "COALESCE(lote, '') = '' AND validade = " + database.Escapar(validade) : // como no cadastro de lotes
        database.SqlMinusculas("lote") + " = " + database.SqlMinusculas(database.Escapar(numero));
    const DataSet dados = database.Execute("SELECT id, fabricacao, validade, u_delete FROM produto_lote WHERE id_produto = " + database.Escapar(produto) +
        " AND " + igual + " ORDER BY u_delete IS NOT NULL, id LIMIT 1");
    Lote resolvido{ wxString(), fabricacao, validade, false };
    if (!dados.linhas.empty()) {
        const wxString antes = dados.linhas[0][2].Left(10), fabricado = dados.linhas[0][1].Left(10);
        resolvido.id = dados.linhas[0][0];
        resolvido.fabricacao = fabricado.empty() ? fabricacao : fabricado;
        resolvido.validade = antes.empty() ? validade : antes;
        if (!antes.empty() && !validade.empty() && antes != validade) {
            const std::string chave = (resolvido.id + "|" + antes + "|" + validade).utf8_string();
            const auto escolha = previa.escolhas.find(chave);
            if (escolha == previa.escolhas.end()) {
                const auto igual_a_este = [&](const Conflito& outro) { return outro.chave == chave; };
                if (std::none_of(previa.conflitos.begin(), previa.conflitos.end(), igual_a_este)) { // pode estar em dois itens
                    previa.conflitos.push_back({ chave, nome, numero, antes, validade });
                }
            }
            else if (escolha->second) { // a fabricacao do outro pode nao combinar com esta validade
                resolvido.validade = validade;
                resolvido.fabricacao = fabricacao.empty() ? (fabricado < validade ? fabricado : wxString()) : fabricacao;
            }
        }
        resolvido.mudou = !dados.linhas[0][3].empty() || resolvido.validade != antes || resolvido.fabricacao != fabricado;
    }
    if (!resolvido.validade.empty() && resolvido.validade < wxString(wxDateTime::Today().FormatISODate())) { // em ISO, a ordem do texto e a das datas
        const wxString aviso = numero.empty() ? wxString::Format(L"\"%s\": o lote venceu em %s.", nome, Dia(resolvido.validade)) :
            wxString::Format(L"\"%s\": o lote \"%s\" venceu em %s.", nome, numero, Dia(resolvido.validade));
        if (std::find(previa.avisos.begin(), previa.avisos.end(), aviso) == previa.avisos.end()) {
            previa.avisos.push_back(aviso);
        }
    }
    return resolvido;
}

void ClassEfetivacaoCompra::PrepararPrecos(Previa& previa) const
{
    struct Soma
    {
        wxString produto;
        Decimal valor, quantidade;
    };
    std::vector<Soma> somas; // o mesmo produto em mais de um item fica com o custo medio
    for (const Json& item : previa.compra.at("itens")) {
        if (item.at("atualiza_custo") != true || Texto(item, "/custo_unitario").empty()) {
            continue;
        }
        const wxString produto = Texto(item, "/produto/id");
        auto soma = std::find_if(somas.begin(), somas.end(), [&](const Soma& outra) { return outra.produto == produto; });
        if (soma == somas.end()) {
            soma = somas.insert(somas.end(), Soma{ produto, Decimal(), Decimal() });
        }
        soma->valor += Numero(item, "/custo_unitario") * Numero(item, "/quantidade_estoque");
        soma->quantidade += Numero(item, "/quantidade_estoque"); // o que faltou foi pago, e nao muda o custo
    }
    const auto chegou = [&](const Soma& soma) {
        const Json& itens = previa.entrada.at("itens");
        return std::any_of(itens.begin(), itens.end(), [&](const Json& item) {
            return Texto(item, "/produto/id") == soma.produto && Numero(item, "/quantidade_estoque").Sinal() > 0;
        });
    };
    somas.erase(std::remove_if(somas.begin(), somas.end(), [&](const Soma& soma) { return !chegou(soma); }), somas.end());
    for (const Soma& soma : somas) {
        const DataSet dados = database.Execute("SELECT sku, nome, preco_custo, markup, preco_venda, ao_atualizar_custo FROM produto WHERE id = " +
            database.Escapar(soma.produto));
        const std::vector<wxString>& linha = dados.linhas.at(0);
        const auto avisar = [&](const wxString& texto) { previa.avisos.push_back("\"" + linha[1] + "\": " + texto); };
        const Decimal custo = (soma.valor / soma.quantidade).Arredondar(CASAS_CUSTO);
        if (custo.Sinal() <= 0) {
            avisar(L"o custo nesta compra é menor que um centavo, e o preço de custo do produto fica como está.");
            continue;
        }
        Preco preco{ soma.produto, linha[0], linha[1], linha[2], linha[3], linha[4], custo.Texto(CASAS_CUSTO), linha[3], linha[4] };
        if (!MesmoPreco(preco.custo_antes, preco.custo)) {
            Decimal markup, venda;
            const bool tem_markup = Decimal::Ler(linha[3], markup), tem_venda = Decimal::Ler(linha[4], venda);
            if (linha[5] == "V" && tem_markup) {
                preco.venda = ClassPreco::Venda(custo, markup).Texto(2);
            }
            else if (linha[5] == "V") {
                avisar(L"o preço de venda fica como está, porque o produto não tem markup.");
            }
            else if (linha[5] == "M" && tem_venda && venda > 0) {
                preco.markup = ClassPreco::Markup(custo, venda).Texto(2);
            }
        }
        if (!MesmoPreco(preco.venda_antes, preco.venda) && !database.Execute("SELECT 1 FROM produto_embalagem WHERE u_delete IS NULL AND preco_venda IS NOT NULL "
                "AND id_produto = " + database.Escapar(soma.produto) + " LIMIT 1").linhas.empty()) {
            avisar(L"o preço de venda muda, e o das embalagens que têm preço próprio fica igual.");
        }
        previa.precos.push_back(preco);
    }
}

void ClassEfetivacaoCompra::PrepararContas(Previa& previa) const
{
    std::vector<wxString> itens;
    for (const ClassRecebimentoPedido::Recebimento& recebimento : previa.recebimentos) {
        itens.push_back(recebimento.item);
    }
    const ClassAdiantamento adiantamento(database);
    const std::vector<ClassAdiantamento::DoPedido> pedidos = adiantamento.DosItens(itens);
    const Json& financeiro = previa.compra.at("financeiro");
    if (financeiro.at("gera_financeiro") == true) {
        for (const Json& parcela : financeiro.at("parcelas")) {
            previa.parcelas.push_back({ Texto(parcela, "/data_vencimento"), Numero(parcela, "/valor") });
        }
    }
    for (const ClassAdiantamento::DoPedido& pedido : pedidos) {
        if (pedido.aberto.Sinal() > 0) {
            previa.avisos.push_back(wxString::Format(L"O pedido %s tem um adiantamento de R$ %s que ainda não foi pago, e por isso não abate nada desta compra. Se ele não vai mais ser pago, exclua em "
                L"Mais > Adiantamento, no pedido.", pedido.pedido, FormatarNumero(pedido.aberto.Texto(2), 2)));
        }
        if (pedido.disponivel.Sinal() > 0 && previa.parcelas.empty()) {
            previa.avisos.push_back(wxString::Format(L"O pedido %s tem R$ %s de adiantamento pago, que não vai ser usado, porque esta compra não gera contas a pagar.", pedido.pedido,
                FormatarNumero(pedido.disponivel.Texto(2), 2)));
        }
    }
    if (!previa.parcelas.empty()) {
        previa.adiantamentos = pedidos;
        previa.usos = ClassAdiantamento::Sugerir(previa.parcelas, ClassAdiantamento::Disponivel(pedidos));
    }
}

ClassEfetivacaoCompra::Previa ClassEfetivacaoCompra::Preparar(const wxString& id, const Escolhas& escolhas) const
{
    ClassCompra regras(database);
    regras.ConferirSituacao(id, "efetivada");
    Previa previa;
    previa.compra = ClassCadastro("compra", database).Ler(id);
    previa.escolhas = escolhas;
    regras.Conferir(previa.compra);
    const ClassConferenciaCompra conferencia(database);
    std::vector<wxString> da_conferencia;
    const bool conferida = Texto(previa.compra, "/situacao") == "F";
    previa.entrada = conferida ? conferencia.Entrada(previa.compra, da_conferencia) : previa.compra;
    std::vector<wxString> pendencias = regras.Pendencias(previa.compra, &previa.entrada);
    previa.recebimentos = ClassRecebimentoPedido(database).Preparar(previa.compra, previa.entrada, previa.pedidos, pendencias);
    if (!pendencias.empty()) {
        wxString mensagem = L"Esta compra ainda não pode ser efetivada:";
        for (const wxString& pendencia : pendencias) {
            mensagem += "\n\n- " + pendencia;
        }
        throw ERPException(mensagem);
    }
    previa.diferencas = ClassRecebimentoPedido(database).Diferencas(previa.compra);
    previa.exige_permissao = !previa.diferencas.empty() && ClassRecebimentoPedido(database).ExigePermissao(previa.compra);
    previa.avisos = regras.Avisos(previa.compra);
    PrepararContas(previa);
    const ClassManifesto::DaCompra nota = ClassManifesto::LerDaCompra(database, id);
    if (nota.cancelada) {
        previa.avisos.insert(previa.avisos.begin(), nota.Aviso() + L" Fale com ele antes de efetivar.");
    }
    previa.avisos.insert(previa.avisos.end(), da_conferencia.begin(), da_conferencia.end());
    if (!conferida && conferencia.QuantasLeituras(id) > 0) {
        previa.avisos.push_back(L"A mercadoria desta compra foi contada, mas a contagem não vai ser usada: entra o que está na nota. Para usar, libere de novo para conferência.");
    }
    for (const Json& item : previa.entrada.at("itens")) {
        const ClassCompra::Controle controle = regras.ControleDoProduto(Texto(item, "/produto/id"));
        if (!controle.estoque || Numero(item, "/quantidade_estoque").Sinal() <= 0) {
            continue;
        }
        previa.movimentos += controle.lote == "N" ? 1 : item.at("lotes").size();
        if (controle.lote != "N") {
            for (const Json& lote : item.at("lotes")) {
                Resolver(Texto(item, "/produto/id"), lote, Texto(item, "/produto/nome"), previa);
            }
        }
    }
    PrepararPrecos(previa);
    return previa;
}

// ---- Efetivar

bool ClassEfetivacaoCompra::PodeAceitar(const Previa& previa) const
{
    return !previa.exige_permissao || ClassUsuario(database).Pode("aceitar_diferenca_compra");
}

void ClassEfetivacaoCompra::Efetivar(const Previa& previa)
{
    const wxString id = Texto(previa.compra, "/id");
    Transacao transacao(database);
    Prender(id);
    const Previa agora = Preparar(id, previa.escolhas);
    if (!agora.conflitos.empty() || agora.compra != previa.compra || agora.entrada != previa.entrada || agora.movimentos != previa.movimentos || agora.precos != previa.precos ||
            agora.pedidos != previa.pedidos || !(agora.adiantamentos == previa.adiantamentos) || agora.diferencas != previa.diferencas || agora.exige_permissao != previa.exige_permissao || !(agora.recebimentos == previa.recebimentos)) {
        throw ERPException(L"A compra, um lote, um pedido ou o preço de um produto mudou enquanto esta tela estava aberta. Clique em Efetivar de novo para conferir.");
    }
    if (!PodeAceitar(agora)) {
        throw ERPException(L"A nota é diferente do pedido de compra, e a empresa exige permissão para aceitar. Peça a quem tem a permissão \"Aceitar diferença entre a nota e o pedido\".");
    }
    GravarEstoque(agora);
    GravarContas(previa); // com os usos que a pessoa escolheu
    GravarPrecos(agora, id);
    database.Execute("UPDATE compra SET situacao = 'E', u_efetivacao = " + SqlUsuario() + ", ts_efetivacao = " + database.SqlAgora() + " WHERE id = " +
        database.Escapar(id));
    ClassRecebimentoPedido(database).Receber(id, agora.recebimentos);
    transacao.Confirmar();
}

wxString ClassEfetivacaoCompra::GravarLote(const wxString& produto, const Json& lote, const Lote& resolvido)
{
    if (resolvido.id.empty()) {
        database.Execute("INSERT INTO produto_lote(id_produto, lote, fabricacao, validade, u_insert, ts_insert) VALUES(" + database.Escapar(produto) + ", " +
            database.Escapar(Texto(lote, "/lote")) + ", " + SqlTexto(resolvido.fabricacao) + ", " + SqlTexto(resolvido.validade) + ", " + SqlUsuario() + ", " +
            database.SqlAgora() + ")");
        return wxString::Format("%lld", database.UltimoId());
    }
    if (resolvido.mudou) { // um excluido volta sem perguntar: a mercadoria dele acabou de chegar
        database.Execute("UPDATE produto_lote SET fabricacao = " + SqlTexto(resolvido.fabricacao) + ", validade = " + SqlTexto(resolvido.validade) +
            ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + ", u_delete = NULL, ts_delete = NULL WHERE id = " +
            database.Escapar(resolvido.id));
    }
    return resolvido.id;
}

// O ICMS ST ja pago, em cada unidade: o que veio cobrado nesta nota ou, se foi pago antes, o que ela informa.
static std::vector<Decimal> ICMSST(const Json& item)
{
    const bool cobrado = Numero(item, "/impostos/v_st").Sinal() > 0;
    const Decimal quantidade = Numero(item, "/quantidade_estoque"), base_fcp = Numero(item, "/impostos/v_bc_fcp_st"), fcp = Numero(item, "/impostos/v_fcp_st");
    const auto unidade = [&](const char* campo) { return (Numero(item, campo) / quantidade).Arredondar(CASAS_ST); };
    Decimal aliquota = Numero(item, cobrado ? "/impostos/p_st" : "/impostos/p_st_ret");
    if (cobrado && base_fcp.Sinal() > 0) { // a da retida ja vem com o FCP
        aliquota += (fcp * Decimal(100) / base_fcp).Arredondar(2);
    }
    return { unidade(cobrado ? "/impostos/v_bc_st" : "/impostos/v_bc_st_ret"), aliquota, unidade(cobrado ? "/impostos/v_st" : "/impostos/v_st_ret"),
        unidade(cobrado ? "/impostos/v_icms" : "/impostos/icms_substituto"), unidade("/impostos/v_bc_fcp_st"), unidade("/impostos/v_fcp_st") };
}

void ClassEfetivacaoCompra::GravarEstoque(const Previa& agora)
{
    const Json& compra = agora.compra;
    const ClassCompra regras(database);
    const DataSet estado = database.Execute("SELECT m.uf FROM pessoa_endereco e JOIN municipio m ON m.id = e.id_municipio WHERE e.u_delete IS NULL AND e.id_pessoa = " +
        database.Escapar(Texto(compra, "/empresa/id")) + " ORDER BY e.padrao DESC, e.id LIMIT 1");
    const wxString uf = estado.linhas.empty() ? wxString() : estado.linhas[0][0];
    for (size_t i = 0; i < compra.at("itens").size(); i++) {
        const Json& item = compra.at("itens")[i];
        const Json& entra = agora.entrada.at("itens")[i];
        const wxString produto = Texto(item, "/produto/id"), local = Texto(item, "/local/id");
        const ClassCompra::Controle controle = regras.ControleDoProduto(produto);
        if (!controle.estoque || Numero(entra, "/quantidade_estoque").Sinal() <= 0) {
            continue;
        }
        const std::vector<Decimal> st = ICMSST(item);
        const bool tem_st = st[0].Sinal() > 0 || st[2].Sinal() > 0;
        wxString impostos = SqlTexto(tem_st ? uf : wxString());
        for (const Decimal& valor : st) {
            impostos += ", " + (tem_st ? valor.Texto(0) : wxString("NULL"));
        }
        const wxString custo = Texto(item, "/custo_unitario").empty() ? wxString("NULL") : Numero(item, "/custo_unitario").Texto(0);
        const auto lancar = [&](const wxString& lote, const Decimal& quantidade) {
            database.Execute("INSERT INTO produto_estoque(id_produto, id_local, id_lote, data, tipo, historico, quantidade, custo_unitario, st_uf, st_base, "
                "st_aliquota, st_valor, icms_substituto, fcp_st_base, fcp_st_valor, id_compra_item, u_insert, ts_insert) VALUES(" + database.Escapar(produto) + ", " +
                database.Escapar(local.empty() ? Texto(compra, "/local/id") : local) + ", " + SqlTexto(lote) + ", " +
                database.Escapar(Texto(compra, "/data_entrada")) + ", 'E', " + database.Escapar(Descricao(compra).Left(100)) + ", " + quantidade.Texto(0) + ", " +
                custo + ", " + impostos + ", " + database.Escapar(Texto(item, "/id")) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
        };
        if (controle.lote == "N") {
            lancar(wxString(), Numero(entra, "/quantidade_estoque"));
            continue;
        }
        for (const Json& lote : entra.at("lotes")) {
            Previa previa; // os avisos ja foram mostrados
            previa.escolhas = agora.escolhas;
            lancar(GravarLote(produto, lote, Resolver(produto, lote, wxString(), previa)), Numero(lote, "/quantidade"));
        }
    }
}

void ClassEfetivacaoCompra::GravarContas(const Previa& previa)
{
    if (previa.parcelas.empty()) {
        return;
    }
    const Json& compra = previa.compra;
    const Json& financeiro = compra.at("financeiro");
    std::vector<ClassParcelas::Parcela> parcelas = previa.parcelas;
    for (ClassParcelas::Parcela& parcela : parcelas) {
        parcela.valor = -parcela.valor; // o valor que sai e negativo
    }
    const wxString emissao = Texto(compra, "/data_emissao"), data = emissao.empty() ? Texto(compra, "/data_entrada") : emissao;
    database.Execute("INSERT INTO movimento_financeiro(tipo, valor, data_emissao, id_empresa, id_pessoa, id_forma_pagamento, id_plano_contas, id_centro_custo, "
        "documento, historico, id_compra, u_insert, ts_insert) VALUES('P', 0, " + database.Escapar(data) + ", " + database.Escapar(Texto(compra, "/empresa/id")) +
        ", " + database.Escapar(Texto(compra, "/fornecedor/id")) + ", " + SqlTexto(Texto(financeiro, "/forma_pagamento/id")) + ", " +
        SqlTexto(Texto(financeiro, "/plano_contas/id")) + ", " + SqlTexto(Texto(financeiro, "/centro_custo/id")) + ", " + SqlTexto(Texto(compra, "/numero")) +
        ", " + database.Escapar(Descricao(compra).Left(255)) + ", " + database.Escapar(Texto(compra, "/id")) + ", " + SqlUsuario() + ", " +
        database.SqlAgora() + ")");
    const wxString primeira = wxString::Format("%lld", database.UltimoId());
    ClassFinanceiro(database).IncluirParcelas(primeira, parcelas);
    if (std::all_of(previa.usos.begin(), previa.usos.end(), [](const Decimal& uso) { return uso.Sinal() == 0; })) {
        return;
    }
    std::vector<wxString> contas;
    for (const auto& linha : database.Execute("SELECT id FROM movimento_financeiro WHERE id_primeira_parcela = " + database.Escapar(primeira) + " ORDER BY parcela").linhas) {
        contas.push_back(linha[0]);
    }
    ClassAdiantamento(database).Usar(Texto(compra, "/id"), Texto(compra, "/data_entrada"), contas, previa.usos, previa.adiantamentos);
}

void ClassEfetivacaoCompra::GravarPrecos(const Previa& previa, const wxString& id)
{
    const auto numero = [](const wxString& texto) {
        Decimal valor;
        return Decimal::Ler(texto, valor) ? valor.Texto(0) : wxString("NULL");
    };
    for (const Preco& preco : previa.precos) {
        database.Execute("UPDATE produto SET preco_custo = " + numero(preco.custo) + ", markup = " + numero(preco.markup) + ", preco_venda = " +
            numero(preco.venda) + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE id = " + database.Escapar(preco.produto));
        ClassPreco(database).Registrar(preco.produto, id);
    }
}

// ---- Estornar

wxString ClassEfetivacaoCompra::Quem(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT u_efetivacao, ts_efetivacao FROM compra WHERE ts_efetivacao IS NOT NULL AND id = " + database.Escapar(id));
    return dados.linhas.empty() ? wxString() : wxString::Format(L"Efetivada por %s em %s.", ClassUsuario(database).Nome(dados.linhas[0][0]),
        Dia(dados.linhas[0][1]) + dados.linhas[0][1].Mid(10, 6));
}

// O que foi pago com um adiantamento nao tem conta corrente, e nao impede: sai junto com a compra.
void ClassEfetivacaoCompra::ConferirContas(const wxString& id) const
{
    const wxString das_compras = "m.id_compra = " + database.Escapar(id);
    const DataSet pagas = database.Execute("SELECT m.id, m.parcela, m.parcelas, m.data_vencimento FROM movimento_financeiro m WHERE m.u_delete IS NULL AND "
        "m.data_pagto IS NOT NULL AND m.id_conta_corrente IS NOT NULL AND " + das_compras + " ORDER BY m.parcela, m.id LIMIT 1");
    if (!pagas.linhas.empty()) {
        const std::vector<wxString>& conta = pagas.linhas[0];
        throw ERPException(wxString::Format(L"A parcela %s de %s, que vence em %s, já foi paga, no total ou em parte. Estorne antes o pagamento, no botão Baixas "
            L"da conta a pagar %s.", conta[1], conta[2], Dia(conta[3]), conta[0]));
    }
    const DataSet remanejadas = database.Execute("SELECT m.parcela, m.parcelas, m.data_vencimento, r.id_novo FROM movimento_financeiro m JOIN "
        "movimento_financeiro_remanejado r ON r.id_antigo = m.id WHERE r.u_delete IS NULL AND " + das_compras + " ORDER BY m.parcela, m.id LIMIT 1");
    if (!remanejadas.linhas.empty()) {
        const std::vector<wxString>& conta = remanejadas.linhas[0];
        throw ERPException(wxString::Format(L"A parcela %s de %s, que venceria em %s, foi remanejada. Desfaça antes o remanejamento, na conta a pagar %s.",
            conta[0], conta[1], Dia(conta[2]), conta[3]));
    }
}

void ClassEfetivacaoCompra::VoltarEstoque(const wxString& id)
{
    const wxString da_compra = "u_delete IS NULL AND id_compra_item IN (SELECT id FROM compra_item WHERE id_compra = " + database.Escapar(id) + ")";
    ClassEstoque estoque(database);
    for (const auto& linha : database.Execute("SELECT DISTINCT id_produto, id_local, id_lote FROM produto_estoque WHERE " + da_compra).linhas) {
        estoque.Guardar({ linha[0], linha[1], linha[2] });
    }
    database.Execute("UPDATE produto_estoque SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE " + da_compra);
    estoque.Conferir();
}

std::vector<wxString> ClassEfetivacaoCompra::VoltarPrecos(const wxString& id)
{
    std::vector<wxString> avisos;
    for (const auto& linha : database.Execute("SELECT DISTINCT h.id_produto, p.nome FROM produto_preco_historico h JOIN produto p ON p.id = h.id_produto WHERE "
        "h.u_delete IS NULL AND h.id_compra = " + database.Escapar(id) + " ORDER BY p.nome").linhas) {
        if (!ClassPreco(database).Desfazer(linha[0], id)) {
            avisos.push_back(wxString::Format(L"O preço de \"%s\" ficou como está, porque mudou depois desta compra.", linha[1]));
        }
    }
    return avisos;
}

std::vector<wxString> ClassEfetivacaoCompra::Estornar(const wxString& id)
{
    Transacao transacao(database);
    Prender(id);
    const DataSet dados = database.Execute("SELECT situacao, ts_conferencia FROM compra WHERE u_delete IS NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty() || dados.linhas[0][0] != "E") {
        throw ERPException(L"Esta compra não está efetivada.");
    }
    ClassDevolucaoCompra::RecusarEstorno(database, id);
    ConferirContas(id);
    VoltarEstoque(id);
    database.Execute("UPDATE movimento_financeiro SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE u_delete IS NULL AND id_compra = " +
        database.Escapar(id));
    const std::vector<wxString> avisos = VoltarPrecos(id);
    database.Execute(wxString("UPDATE compra SET situacao = ") + (dados.linhas[0][1].empty() ? "'D'" : "'F'") + ", u_efetivacao = NULL, ts_efetivacao = NULL WHERE id = " + database.Escapar(id));
    ClassRecebimentoPedido(database).Devolver(id);
    transacao.Confirmar();
    return avisos;
}

// ---- Nas outras telas

void ClassEfetivacaoCompra::RecusarMovimento(ClassDatabase& database, const wxString& id, const wxString& acao)
{
    const DataSet dados = database.Execute("SELECT i.id_compra FROM produto_estoque e JOIN compra_item i ON i.id = e.id_compra_item WHERE e.id = " + database.Escapar(id));
    if (!dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"Este movimento veio da compra %s. Para %s, estorne a compra, em Operações > Compras.", dados.linhas[0][0], acao));
    }
}

void ClassEfetivacaoCompra::RecusarConta(ClassDatabase& database, const wxString& id, const wxString& acao)
{
    const DataSet dados = database.Execute("SELECT id_compra FROM movimento_financeiro WHERE id_compra IS NOT NULL AND id = " + database.Escapar(id));
    if (!dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"Esta conta veio da compra %s. Para %s, estorne a compra, em Operações > Compras.", dados.linhas[0][0], acao));
    }
}
