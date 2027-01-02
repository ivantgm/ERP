#include "ClassRecebimentoPedido.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <wx/tokenzr.h>
#include <algorithm>

using Json = ClassRecebimentoPedido::Json;
using Caminho = Json::json_pointer;

static const int CASAS = 3; // da unidade do produto, como em ClassRateio
static const int CASAS_PEDIDO = 4; // da unidade do pedido

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

static Decimal Ler(const wxString& texto)
{
    Decimal numero;
    return Decimal::Ler(texto, numero) ? numero : Decimal();
}

static Decimal Menor(const Decimal& um, const Decimal& outro)
{
    return outro < um ? outro : um;
}

static wxString Juntar(const std::vector<wxString>& textos)
{
    wxString junto;
    for (const wxString& texto : textos) {
        junto += (junto.empty() ? "" : ", ") + texto;
    }
    return junto;
}

static wxString NasCompras(const std::vector<wxString>& compras)
{
    return compras.size() == 1 ? "na compra " + compras[0] + L", que não foi efetivada" : "nas compras " + Juntar(compras) + L", que não foram efetivadas";
}

wxString ClassRecebimentoPedido::Mostrar(const Decimal& quantidade)
{
    return FormatarNumero(quantidade.Texto(0), 0);
}

wxString ClassRecebimentoPedido::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

// ---- O saldo

Decimal ClassRecebimentoPedido::Item::Saldo(void) const
{
    const Decimal saldo = (pedida - cancelada - recebida).Arredondar(CASAS);
    return saldo.Sinal() < 0 ? Decimal() : saldo; // pode ter chegado mais
}

Decimal ClassRecebimentoPedido::Item::Disponivel(void) const
{
    const Decimal disponivel = (Saldo() - reservada).Arredondar(CASAS);
    return disponivel.Sinal() < 0 ? Decimal() : disponivel;
}

static std::vector<ClassRecebimentoPedido::Item::Entrega> Programadas(const wxString& texto, const Decimal& fator)
{
    std::vector<ClassRecebimentoPedido::Item::Entrega> entregas;
    const Json lista = Json::parse(texto.utf8_string(), nullptr, false);
    if (lista.is_array()) {
        for (const Json& entrega : lista) {
            entregas.push_back({ Texto(entrega, "/data"), (Numero(entrega, "/quantidade") * fator).Arredondar(CASAS) });
        }
        std::stable_sort(entregas.begin(), entregas.end(), [](const auto& uma, const auto& outra) { return uma.data < outra.data; });
    }
    return entregas;
}

// A primeira programada que o que ja saiu do saldo nao cobre.
static wxString ProximaEntrega(const ClassRecebimentoPedido::Item& item)
{
    Decimal acumulado;
    for (const ClassRecebimentoPedido::Item::Entrega& entrega : item.programadas) {
        acumulado += entrega.quantidade;
        if (acumulado > item.cancelada + item.recebida) {
            return entrega.data;
        }
    }
    return item.entrega_geral;
}

std::vector<ClassRecebimentoPedido::Item> ClassRecebimentoPedido::Ler(const wxString& onde, const wxString& compra) const
{
    const auto soma = [&](const wxString& coluna, const wxString& quais) {
        return "(SELECT SUM(l." + coluna + ") FROM compra_item_pedido l JOIN compra_item ci ON ci.id = l.id_compra_item JOIN compra c ON c.id = ci.id_compra "
            "WHERE l.u_delete IS NULL AND ci.u_delete IS NULL AND c.u_delete IS NULL AND l.id_pedido_compra_item = i.id AND " + quais + ")";
    };
    const DataSet dados = database.Execute("SELECT i.id, i.id_pedido_compra, i.posicao, i.descricao, i.id_produto, u.sigla, p.situacao, p.id_empresa, p.id_fornecedor, i.fator, "
        "i.quantidade_estoque, i.quantidade_cancelada, i.entregas, i.data_entrega, p.data_entrega, i.u_delete, p.u_delete, " +
        soma("quantidade_recebida", "c.situacao = 'E'") + ", " +
        soma("quantidade_devolvida", "c.situacao = 'E'") + ", " +
        soma("quantidade", "c.situacao <> 'E'" + (compra.empty() ? wxString() : " AND c.id <> " + database.Escapar(compra))) +
        " FROM pedido_compra_item i JOIN pedido_compra p ON p.id = i.id_pedido_compra LEFT JOIN produto t ON t.id = i.id_produto LEFT JOIN unidade u ON u.id = t.id_unidade "
        "WHERE " + onde + " ORDER BY i.id_pedido_compra, i.posicao, i.id");
    std::vector<Item> itens;
    for (const std::vector<wxString>& linha : dados.linhas) {
        Item item;
        item.id = linha[0];
        item.pedido = linha[1];
        item.posicao = linha[2];
        item.descricao = linha[3];
        item.produto = linha[4];
        item.unidade = linha[5];
        item.situacao = linha[6];
        item.empresa = linha[7];
        item.fornecedor = linha[8];
        item.fator = ::Ler(linha[9]);
        item.pedida = ::Ler(linha[10]);
        item.cancelada = (::Ler(linha[11]) * item.fator).Arredondar(CASAS);
        item.devolvida = ::Ler(linha[18]).Arredondar(CASAS);
        item.recebida = ::Ler(linha[17]).Arredondar(CASAS) - item.devolvida;
        item.reservada = ::Ler(linha[19]).Arredondar(CASAS);
        item.programadas = Programadas(linha[12], item.fator);
        item.entrega_geral = (linha[13].empty() ? linha[14] : linha[13]).Left(10);
        item.entrega = ProximaEntrega(item);
        item.excluido = !linha[15].empty() || !linha[16].empty();
        itens.push_back(item);
    }
    return itens;
}

// ---- Ligar

static wxString Cabeca(const Json& item)
{
    return Texto(item, "/produto/id") + ":" + Numero(item, "/quantidade_estoque").Texto(0);
}

std::vector<ClassRecebimentoPedido::Ligacao> ClassRecebimentoPedido::Ligacoes(const Json& item)
{
    std::vector<Ligacao> ligacoes;
    wxStringTokenizer partes(Texto(item, "/ligacao").AfterFirst('|'), ";");
    while (partes.HasMoreTokens()) {
        const wxString parte = partes.GetNextToken();
        ligacoes.push_back({ parte.BeforeFirst('='), ::Ler(parte.AfterFirst('=')) });
    }
    return ligacoes;
}

void ClassRecebimentoPedido::Ligar(Json& item, const std::vector<Ligacao>& ligacoes) const
{
    wxString texto, ids;
    for (const Ligacao& ligacao : ligacoes) {
        if (ligacao.quantidade.Sinal() > 0) {
            texto += (texto.empty() ? "" : ";") + ligacao.item + "=" + ligacao.quantidade.Texto(0);
            ids += (ids.empty() ? "" : ", ") + database.Escapar(ligacao.item);
        }
    }
    std::vector<wxString> pedidos;
    if (!ids.empty()) {
        for (const auto& linha : database.Execute("SELECT DISTINCT id_pedido_compra FROM pedido_compra_item WHERE id IN (" + ids + ") ORDER BY id_pedido_compra").linhas) {
            pedidos.push_back(linha[0]);
        }
    }
    item["ligacao"] = (Cabeca(item) + "|" + texto).utf8_string();
    item["pedido"] = Juntar(pedidos).utf8_string();
}

void ClassRecebimentoPedido::Completar(Json& compra) const
{
    std::map<wxString, std::vector<Ligacao>> gravadas;
    const wxString id = Texto(compra, "/id");
    if (!id.empty()) {
        for (const auto& linha : database.Execute("SELECT l.id_compra_item, l.id_pedido_compra_item, l.quantidade FROM compra_item_pedido l JOIN compra_item i ON i.id = l.id_compra_item "
                "WHERE l.u_delete IS NULL AND i.id_compra = " + database.Escapar(id) + " ORDER BY l.id").linhas) {
            gravadas[linha[0]].push_back({ linha[1], ::Ler(linha[2]) });
        }
    }
    for (Json& item : compra.at("itens")) {
        const auto ligacoes = gravadas.find(Texto(item, "/id"));
        if (ligacoes != gravadas.end()) {
            Ligar(item, ligacoes->second);
        }
        else if (!Texto(item, "/id").empty()) {
            item["ligacao"] = "";
            item["pedido"] = "";
        }
    }
}

std::vector<ClassRecebimentoPedido::Item> ClassRecebimentoPedido::Abertos(const Json& compra) const
{
    const wxString empresa = Texto(compra, "/empresa/id"), fornecedor = Texto(compra, "/fornecedor/id");
    std::vector<Item> abertos;
    if (empresa.empty() || fornecedor.empty()) {
        return abertos;
    }
    for (const Item& item : Ler("p.u_delete IS NULL AND i.u_delete IS NULL AND p.situacao IN ('E', 'P') AND i.id_produto IS NOT NULL AND p.id_empresa = " +
            database.Escapar(empresa) + " AND p.id_fornecedor = " + database.Escapar(fornecedor), Texto(compra, "/id"))) {
        if (item.Disponivel().Sinal() > 0) {
            abertos.push_back(item);
        }
    }
    std::stable_sort(abertos.begin(), abertos.end(), [](const Item& um, const Item& outro) { // a sem data fica por ultimo
        return um.entrega.empty() != outro.entrega.empty() ? outro.entrega.empty() : um.entrega < outro.entrega;
    });
    return abertos;
}

// O que cada item dos pedidos ainda pode dar, sem o que os itens desta entrada ja usam.
static std::map<wxString, Decimal> Restantes(const std::vector<ClassRecebimentoPedido::Item>& abertos, const Json& itens)
{
    std::map<wxString, Decimal> restantes;
    for (const ClassRecebimentoPedido::Item& aberto : abertos) {
        restantes[aberto.id] = aberto.Disponivel();
    }
    for (const Json& item : itens) {
        for (const ClassRecebimentoPedido::Ligacao& ligacao : ClassRecebimentoPedido::Ligacoes(item)) {
            restantes[ligacao.item] = restantes[ligacao.item] - ligacao.quantidade;
        }
    }
    return restantes;
}

// Usa ate "falta" do que resta em um item do pedido.
static void Usar(std::vector<ClassRecebimentoPedido::Ligacao>& ligacoes, Decimal& falta, std::map<wxString, Decimal>& restantes, const wxString& item)
{
    const Decimal usa = Menor(falta, restantes[item]);
    if (usa.Sinal() <= 0) {
        return;
    }
    const auto igual = std::find_if(ligacoes.begin(), ligacoes.end(), [&](const ClassRecebimentoPedido::Ligacao& outra) { return outra.item == item; });
    if (igual == ligacoes.end()) {
        ligacoes.push_back({ item, usa });
    }
    else {
        igual->quantidade += usa;
    }
    falta = falta - usa;
    restantes[item] = restantes[item] - usa;
}

void ClassRecebimentoPedido::Distribuir(Json& compra, bool tudo) const
{
    Json& itens = compra.at("itens");
    if (tudo) {
        for (Json& item : itens) {
            item["ligacao"] = "";
            item["pedido"] = "";
        }
    }
    const std::vector<Item> abertos = Abertos(compra);
    std::map<wxString, Decimal> restantes = Restantes(abertos, itens);
    for (Json& item : itens) {
        const wxString produto = Texto(item, "/produto/id");
        if (produto.empty() || !Texto(item, "/ligacao").empty()) {
            continue;
        }
        std::vector<Ligacao> ligacoes;
        Decimal falta = Numero(item, "/quantidade_estoque");
        for (const Item& aberto : abertos) {
            if (aberto.produto == produto) {
                Usar(ligacoes, falta, restantes, aberto.id);
            }
        }
        Ligar(item, ligacoes);
    }
}

std::map<wxString, ClassRecebimentoPedido::Item> ClassRecebimentoPedido::LerLigados(const Json& compra) const
{
    wxString ids;
    for (const Json& item : compra.at("itens")) {
        for (const Ligacao& ligacao : Ligacoes(item)) {
            ids += (ids.empty() ? "" : ", ") + database.Escapar(ligacao.item);
        }
    }
    std::map<wxString, Item> ligados;
    if (!ids.empty()) {
        for (const Item& item : Ler("i.id IN (" + ids + ")", Texto(compra, "/id"))) {
            ligados[item.id] = item;
        }
    }
    return ligados;
}

void ClassRecebimentoPedido::Acertar(Json& compra) const
{
    const Json& todos = compra.at("itens");
    if (std::all_of(todos.begin(), todos.end(), [](const Json& item) { return Texto(item, "/ligacao").empty(); })) {
        return; // compra sem pedido
    }
    const std::map<wxString, Item> ligados = LerLigados(compra);
    const wxString empresa = Texto(compra, "/empresa/id"), fornecedor = Texto(compra, "/fornecedor/id");
    Json& itens = compra.at("itens");
    for (Json& item : itens) { // antes o que sai, para sobrar para quem aumentou
        const wxString antes = Texto(item, "/ligacao"), produto = Texto(item, "/produto/id");
        if (antes.empty()) {
            continue;
        }
        if (antes.BeforeFirst(':') != produto) { // o que foi decidido era do outro produto
            item["ligacao"] = "";
            item["pedido"] = "";
            continue;
        }
        std::vector<Ligacao> ligacoes = Ligacoes(item);
        const size_t quantas = ligacoes.size();
        ligacoes.erase(std::remove_if(ligacoes.begin(), ligacoes.end(), [&](const Ligacao& ligacao) {
            const auto ligado = ligados.find(ligacao.item);
            return ligado == ligados.end() || ligado->second.empresa != empresa || ligado->second.fornecedor != fornecedor;
        }), ligacoes.end());
        if (ligacoes.empty() && quantas > 0) {
            item["ligacao"] = "";
            item["pedido"] = "";
            continue;
        }
        Decimal sobra = Numero(item, "/quantidade_estoque");
        const bool mudou = ligacoes.size() != quantas || antes.BeforeFirst('|') != Cabeca(item);
        if (!mudou || ::Ler(antes.BeforeFirst('|').AfterFirst(':')) < sobra) {
            continue;
        }
        for (Ligacao& ligacao : ligacoes) { // diminuiu: sai do ultimo
            ligacao.quantidade = Menor(ligacao.quantidade, sobra);
            sobra = sobra - ligacao.quantidade;
        }
        Ligar(item, ligacoes);
    }
    std::map<wxString, Decimal> restantes = Restantes(Abertos(compra), itens);
    for (Json& item : itens) {
        const wxString antes = Texto(item, "/ligacao");
        if (antes.empty() || antes.BeforeFirst('|') == Cabeca(item)) {
            continue;
        }
        std::vector<Ligacao> ligacoes = Ligacoes(item);
        Decimal ligada;
        for (const Ligacao& ligacao : ligacoes) {
            ligada += ligacao.quantidade;
        }
        if (ligada == ::Ler(antes.BeforeFirst('|').AfterFirst(':'))) { // estava ligado por inteiro, e continua
            Decimal falta = Numero(item, "/quantidade_estoque") - ligada;
            for (const Ligacao& ligacao : std::vector<Ligacao>(ligacoes)) {
                Usar(ligacoes, falta, restantes, ligacao.item);
            }
        }
        Ligar(item, ligacoes);
    }
}

void ClassRecebimentoPedido::LigarPelaNota(Json& compra, const std::vector<std::pair<wxString, wxString>>& citados, std::vector<wxString>& avisos) const
{
    Json& itens = compra.at("itens");
    const std::vector<Item> abertos = Abertos(compra);
    std::map<wxString, Decimal> restantes = Restantes(abertos, itens);
    for (size_t i = 0; i < itens.size() && i < citados.size(); i++) {
        long long numero = 0, posicao = 0;
        const wxString produto = Texto(itens[i], "/produto/id");
        if (produto.empty() || !Texto(itens[i], "/ligacao").empty() || !citados[i].first.ToLongLong(&numero) || numero <= 0) {
            continue; // ha fornecedor que escreve ali outra coisa
        }
        citados[i].second.ToLongLong(&posicao);
        const wxString pedido = wxString::Format("%lld", numero);
        std::vector<Ligacao> ligacoes;
        const Decimal quantidade = Numero(itens[i], "/quantidade_estoque");
        Decimal falta = quantidade;
        for (const bool mesmo_item : { true, false }) { // o produto pode estar em dois itens do pedido
            for (const Item& aberto : abertos) {
                if (aberto.pedido == pedido && aberto.produto == produto && (aberto.posicao == wxString::Format("%lld", posicao)) == mesmo_item) {
                    Usar(ligacoes, falta, restantes, aberto.id);
                }
            }
        }
        const wxString nome = ClassCompra::NomeDoItem(itens[i], i);
        if (!ligacoes.empty()) {
            Ligar(itens[i], ligacoes);
            if (falta.Sinal() > 0) {
                avisos.push_back(nome + wxString::Format(L"a nota traz %s, e no pedido %s só há %s para receber.", Mostrar(quantidade), pedido, Mostrar(quantidade - falta)));
            }
            continue;
        }
        // So avisa se o numero e mesmo de um pedido para este fornecedor: o sistema dele pode por outro ali.
        const DataSet dados = database.Execute("SELECT situacao FROM pedido_compra WHERE u_delete IS NULL AND id = " + database.Escapar(pedido) + " AND id_fornecedor = " +
            database.Escapar(Texto(compra, "/fornecedor/id")) + " AND id_empresa = " + database.Escapar(Texto(compra, "/empresa/id")));
        if (dados.linhas.empty()) {
            continue;
        }
        const wxString situacao = dados.linhas[0][0];
        const std::vector<wxString> abertas = Abertas(pedido);
        avisos.push_back(nome + wxString::Format(L"a nota cita o pedido %s, ", pedido) + (situacao == "D" ? wxString(L"que ainda está em digitação. Marque como enviado para poder ligar.") :
            situacao == "C" ? wxString(L"que está cancelado.") : situacao == "R" ? wxString(L"que já foi todo recebido.") :
            wxString(L"mas não há nada deste produto para receber nele.") + (abertas.empty() ? wxString() : L" Ele já está " + NasCompras(abertas) + ".")));
    }
}

std::vector<wxString> ClassRecebimentoPedido::PedidosPossiveis(const Json& compra) const
{
    std::set<wxString> produtos;
    for (const Json& item : compra.at("itens")) {
        if (Texto(item, "/ligacao").empty()) {
            produtos.insert(Texto(item, "/produto/id"));
        }
    }
    std::vector<wxString> pedidos;
    if (produtos.empty()) {
        return pedidos;
    }
    const std::vector<Item> abertos = Abertos(compra);
    const std::map<wxString, Decimal> restantes = Restantes(abertos, compra.at("itens"));
    for (const Item& item : abertos) {
        if (produtos.count(item.produto) > 0 && restantes.at(item.id).Sinal() > 0 && std::find(pedidos.begin(), pedidos.end(), item.pedido) == pedidos.end()) {
            pedidos.push_back(item.pedido);
        }
    }
    return pedidos;
}

void ClassRecebimentoPedido::Conferir(const Json& compra) const
{
    const std::map<wxString, Item> ligados = LerLigados(compra);
    const Json& itens = compra.at("itens");
    std::map<wxString, Decimal> usado;
    for (size_t i = 0; i < itens.size(); i++) {
        Decimal soma;
        const auto falha = [&](const wxString& mensagem) { return CampoException(ClassCompra::NomeDoItem(itens[i], i) + mensagem + L" Acerte no botão Pedidos.", "/itens"); };
        for (const Ligacao& ligacao : Ligacoes(itens[i])) {
            const auto ligado = ligados.find(ligacao.item);
            if (ligado == ligados.end() || ligado->second.excluido) {
                throw falha(L"o item do pedido foi excluído.");
            }
            const Item& item = ligado->second;
            if (!item.Aberto()) {
                throw falha(wxString::Format(item.situacao == "C" ? L"o pedido %s foi cancelado." : L"o pedido %s não está mais aberto.", item.pedido));
            }
            if (item.fornecedor != Texto(compra, "/fornecedor/id") || item.empresa != Texto(compra, "/empresa/id")) {
                throw falha(wxString::Format(L"o pedido %s é de outro fornecedor ou de outra empresa.", item.pedido));
            }
            if (item.produto != Texto(itens[i], "/produto/id")) {
                throw falha(wxString::Format(L"o item %s do pedido %s é de outro produto.", item.posicao, item.pedido));
            }
            usado[item.id] += ligacao.quantidade;
            if (usado[item.id] > item.Disponivel()) {
                throw falha(wxString::Format(L"o item %s do pedido %s só tem %s para receber, e foram ligados %s.", item.posicao, item.pedido, Mostrar(item.Disponivel()),
                    Mostrar(usado[item.id])));
            }
            soma += ligacao.quantidade;
        }
        if (soma > Numero(itens[i], "/quantidade_estoque")) {
            throw falha(wxString::Format(L"foram ligados %s aos pedidos, e o item tem %s.", Mostrar(soma), Mostrar(Numero(itens[i], "/quantidade_estoque"))));
        }
    }
}

void ClassRecebimentoPedido::Gravar(const Json& gravada, const Json& ligada)
{
    const auto em_ordem = [](const Json& compra) {
        std::vector<Json> itens(compra.at("itens").begin(), compra.at("itens").end());
        std::stable_sort(itens.begin(), itens.end(), [](const Json& um, const Json& outro) { return Numero(um, "/posicao") < Numero(outro, "/posicao"); });
        return itens;
    };
    const std::vector<Json> itens = em_ordem(gravada), da_tela = em_ordem(ligada);
    if (itens.size() != da_tela.size()) {
        throw ERPException(L"A ligação com os pedidos não pôde ser gravada. Abra a compra de novo.");
    }
    wxString ids;
    for (const auto& ligado : LerLigados(ligada)) {
        ids += (ids.empty() ? "" : ", ") + database.Escapar(ligado.second.pedido);
    }
    if (!ids.empty()) { // quem chegar depois espera, e ve o que esta reservou
        database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id IN (" + ids + ")");
        Json conferida = ligada;
        conferida["id"] = gravada.at("id");
        Conferir(conferida);
    }
    std::map<std::pair<wxString, wxString>, std::pair<wxString, Decimal>> antes; // pelos dois itens
    for (const auto& linha : database.Execute("SELECT l.id, l.id_compra_item, l.id_pedido_compra_item, l.quantidade FROM compra_item_pedido l JOIN compra_item i ON i.id = l.id_compra_item "
            "WHERE l.u_delete IS NULL AND i.id_compra = " + database.Escapar(Texto(gravada, "/id"))).linhas) {
        antes[{ linha[1], linha[2] }] = { linha[0], ::Ler(linha[3]) };
    }
    for (size_t i = 0; i < itens.size(); i++) {
        for (const Ligacao& ligacao : Ligacoes(da_tela[i])) {
            const wxString item = Texto(itens[i], "/id");
            const auto antiga = antes.find({ item, ligacao.item });
            if (antiga == antes.end()) {
                database.Execute("INSERT INTO compra_item_pedido(id_compra_item, id_pedido_compra_item, quantidade, u_insert, ts_insert) VALUES(" + database.Escapar(item) + ", " +
                    database.Escapar(ligacao.item) + ", " + ligacao.quantidade.Texto(0) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
                continue;
            }
            if (antiga->second.second != ligacao.quantidade) {
                database.Execute("UPDATE compra_item_pedido SET quantidade = " + ligacao.quantidade.Texto(0) + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() +
                    " WHERE id = " + database.Escapar(antiga->second.first));
            }
            antes.erase(antiga);
        }
    }
    for (const auto& antiga : antes) { // inclusive as de um item que saiu da compra
        database.Execute("UPDATE compra_item_pedido SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE id = " + database.Escapar(antiga.second.first));
    }
}

// ---- Comparar

namespace {
    struct Combinado // um item do pedido
    {
        wxString pedido, unidade;
        Decimal quantidade, valor;
    };
}

// O que pode sobrar so do arredondamento para centavos, no valor e no desconto de cada documento.
static Decimal Centavos(const Decimal& quantidade, const Decimal& pedida)
{
    return (Decimal(1) + quantidade / pedida) / Decimal(100);
}

static wxString Preco(const Decimal& valor)
{
    const Decimal preco = valor.Arredondar(4);
    return "R$ " + FormatarNumero(preco.Texto(0), preco == preco.Arredondar(2) ? 2 : 4);
}

static wxString Porcento(const Decimal& parte, const Decimal& inteiro)
{
    return FormatarNumero((parte * Decimal(100) / inteiro).Arredondar(2).Texto(0), 0) + "%";
}

static wxString DoPrazo(ClassDatabase& database, const Json& compra, const std::vector<wxString>& pedidos)
{
    const Json& financeiro = compra.at("financeiro");
    const wxString emissao = Texto(compra, "/data_emissao"), base = emissao.empty() ? Texto(compra, "/data_entrada") : emissao;
    const Decimal total = Numero(compra, "/valores/v_total");
    std::vector<wxString> datas;
    for (const Json& parcela : financeiro.at("parcelas")) {
        datas.push_back(Texto(parcela, "/data_vencimento"));
    }
    if (financeiro.at("gera_financeiro") != true || datas.empty() || base.empty() || total.Sinal() <= 0) {
        return wxString();
    }
    std::sort(datas.begin(), datas.end()); // em ISO, a ordem do texto e a das datas
    wxString diferenca;
    for (const auto& linha : database.Execute("SELECT id_condicao_pagamento, MIN(id) FROM pedido_compra WHERE id_condicao_pagamento IS NOT NULL AND id IN (" + Juntar(pedidos) +
            ") GROUP BY id_condicao_pagamento ORDER BY MIN(id)").linhas) {
        const ClassParcelas::Condicao condicao = ClassParcelas::Ler(database, linha[0]);
        std::vector<ClassParcelas::Parcela> previstas;
        try {
            previstas = ClassParcelas::Gerar(total, base, condicao);
        }
        catch (const ERPException&) {
            continue; // nao da um centavo para cada parcela
        }
        bool antes = false;
        for (size_t i = 0; i < datas.size() && !antes; i++) { // a ultima compara com a ultima
            const wxString& prevista = previstas.at(i + 1 == datas.size() ? previstas.size() - 1 : std::min(i, previstas.size() - 1)).vencimento;
            if (datas[i] < prevista) {
                antes = true;
                diferenca = wxString::Format(L"Pagamento: a parcela %zu de %zu vence em %s. Pela condição \"%s\", do pedido %s, seria em %s.", i + 1, datas.size(),
                    DataNaTela(Json(datas[i].utf8_string())), condicao.nome, linha[1], DataNaTela(Json(prevista.utf8_string())));
            }
        }
        if (!antes) {
            return wxString(); // com mais de um pedido, basta atender a um deles
        }
    }
    return diferenca;
}

std::vector<wxString> ClassRecebimentoPedido::Diferencas(const Json& registro) const
{
    Json compra = registro;
    Completar(compra);
    std::map<wxString, Combinado> combinados;
    std::vector<wxString> pedidos;
    wxString ids;
    for (const auto& ligado : LerLigados(compra)) {
        ids += (ids.empty() ? "" : ", ") + database.Escapar(ligado.first);
        combinados[ligado.first].unidade = ligado.second.unidade;
    }
    std::vector<wxString> diferencas;
    if (ids.empty()) {
        return diferencas;
    }
    for (const auto& linha : database.Execute("SELECT id, id_pedido_compra, quantidade_estoque, valor_total, desconto FROM pedido_compra_item WHERE id IN (" + ids +
            ") ORDER BY id_pedido_compra").linhas) {
        Combinado& combinado = combinados[linha[0]];
        combinado.pedido = linha[1];
        combinado.quantidade = ::Ler(linha[2]);
        combinado.valor = ::Ler(linha[3]) - ::Ler(linha[4]);
        if (std::find(pedidos.begin(), pedidos.end(), linha[1]) == pedidos.end()) {
            pedidos.push_back(linha[1]);
        }
    }
    const DataSet dados = database.Execute("SELECT compra_tolerancia_preco, compra_tolerancia_quantidade FROM empresa WHERE id_pessoa = " + database.Escapar(Texto(compra, "/empresa/id")));
    const Decimal do_preco = dados.linhas.empty() ? Decimal() : ::Ler(dados.linhas[0][0]), da_quantidade = dados.linhas.empty() ? Decimal() : ::Ler(dados.linhas[0][1]);

    struct Soma // de um produto, que pode estar em mais de um item
    {
        wxString nome, unidade, pedidos;
        Decimal entra, ligada;
    };
    std::vector<wxString> ordem;
    std::map<wxString, Soma> somas;
    const Json& itens = compra.at("itens");
    for (size_t i = 0; i < itens.size(); i++) {
        const Decimal quantidade = Numero(itens[i], "/quantidade_estoque");
        const wxString produto = Texto(itens[i], "/produto/id");
        if (quantidade.Sinal() <= 0) {
            continue;
        }
        if (somas.count(produto) == 0) {
            ordem.push_back(produto);
            somas[produto].nome = Texto(itens[i], "/produto/nome");
            somas[produto].unidade = Texto(itens[i], "/produto/un");
        }
        Soma& soma = somas[produto];
        soma.entra += quantidade;
        const Decimal valor = Numero(itens[i], "/valor_total") - Numero(itens[i], "/desconto");
        for (const Ligacao& ligacao : Ligacoes(itens[i])) {
            const Combinado& combinado = combinados.at(ligacao.item);
            soma.ligada += ligacao.quantidade;
            if (!(", " + soma.pedidos + ",").Contains(", " + combinado.pedido + ",")) {
                soma.pedidos += (soma.pedidos.empty() ? "" : ", ") + combinado.pedido;
            }
            if (combinado.quantidade.Sinal() <= 0) {
                continue;
            }
            // Pelo valor de tudo o que veio, e nao pelo de uma unidade, que pode ser uma dizima.
            const Decimal previsto = combinado.valor * quantidade / combinado.quantidade, a_mais = valor - previsto, diferenca = a_mais.Sinal() < 0 ? -a_mais : a_mais;
            if (!(diferenca > previsto * do_preco / Decimal(100) + Centavos(quantidade, combinado.quantidade))) {
                continue;
            }
            diferencas.push_back(ClassCompra::NomeDoItem(itens[i], i) + wxString::Format(L"o preço na nota é %s por %s, e no pedido %s é %s", Preco(valor / quantidade),
                combinado.unidade.empty() ? wxString("unidade") : combinado.unidade, combinado.pedido, Preco(combinado.valor / combinado.quantidade)) + (previsto.Sinal() <= 0 ? wxString(".") :
                ", " + Porcento(diferenca, previsto) + (a_mais.Sinal() > 0 ? L" a mais." : L" a menos.")));
        }
    }
    for (const wxString& produto : ordem) {
        const Soma& soma = somas.at(produto);
        const Decimal sobra = soma.entra - soma.ligada;
        if (soma.ligada.Sinal() <= 0) {
            diferencas.push_back(wxString::Format(L"\"%s\": não foi pedido, ou não está ligado a nenhum pedido.", soma.nome));
        }
        else if (sobra > soma.ligada * da_quantidade / Decimal(100)) {
            diferencas.push_back(wxString::Format(L"\"%s\": a nota traz %s %s, e só %s são do pedido %s, %s a mais.", soma.nome, Mostrar(soma.entra), soma.unidade, Mostrar(soma.ligada),
                soma.pedidos, Porcento(sobra, soma.ligada)));
        }
    }
    const wxString prazo = DoPrazo(database, compra, pedidos);
    if (!prazo.empty()) {
        diferencas.push_back(prazo);
    }
    return diferencas;
}

bool ClassRecebimentoPedido::ExigePermissao(const Json& compra) const
{
    return !database.Execute("SELECT 1 FROM empresa WHERE compra_diferenca = 'P' AND id_pessoa = " + database.Escapar(Texto(compra, "/empresa/id"))).linhas.empty();
}

// ---- Efetivar

std::vector<ClassRecebimentoPedido::Recebimento> ClassRecebimentoPedido::Preparar(const Json& compra, const Json& entrada, std::vector<wxString>& textos,
    std::vector<wxString>& pendencias) const
{
    Json ligada = compra;
    Completar(ligada);
    const std::map<wxString, Item> ligados = LerLigados(ligada);
    std::map<std::pair<wxString, wxString>, wxString> linhas; // o id de cada ligacao
    for (const auto& linha : database.Execute("SELECT l.id, l.id_compra_item, l.id_pedido_compra_item FROM compra_item_pedido l JOIN compra_item i ON i.id = l.id_compra_item "
            "WHERE l.u_delete IS NULL AND i.id_compra = " + database.Escapar(Texto(compra, "/id"))).linhas) {
        linhas[{ linha[1], linha[2] }] = linha[0];
    }
    std::vector<Recebimento> recebimentos;
    std::map<wxString, Decimal> chega, ligado_ao_item;
    std::vector<Decimal> sobras;
    const Json& itens = ligada.at("itens");
    for (size_t i = 0; i < itens.size(); i++) {
        Decimal sobra = Numero(entrada.at("itens").at(i), "/quantidade_estoque");
        for (const Ligacao& ligacao : Ligacoes(itens[i])) {
            const Item& item = ligados.at(ligacao.item);
            if (!item.Aberto()) {
                pendencias.push_back(ClassCompra::NomeDoItem(itens[i], i) + wxString::Format(item.situacao == "C" ? L"o pedido %s foi cancelado." : L"o pedido %s não está mais aberto.",
                    item.pedido) + L" Acerte no botão Pedidos, com a compra em digitação.");
            }
            const Decimal recebe = Menor(ligacao.quantidade, sobra);
            sobra = sobra - recebe;
            chega[item.id] += recebe;
            ligado_ao_item[item.id] += ligacao.quantidade;
            recebimentos.push_back({ linhas.at({ Texto(itens[i], "/id"), item.id }), item.id, recebe });
        }
        sobras.push_back(sobra);
    }
    size_t atual = 0;
    for (size_t i = 0; i < itens.size(); i++) { // a contagem achou mais do que a nota: completa os mesmos pedidos
        const size_t quantas = Ligacoes(itens[i]).size();
        const Decimal a_mais = Numero(entrada.at("itens").at(i), "/quantidade_estoque") - Numero(itens[i], "/quantidade_estoque");
        Decimal extra = a_mais.Sinal() > 0 ? Menor(a_mais, sobras[i]) : Decimal();
        for (size_t j = 0; j < quantas; j++, atual++) {
            Recebimento& recebimento = recebimentos[atual];
            const Item& item = ligados.at(recebimento.item);
            const Decimal cabe = item.Disponivel() - std::max(chega[item.id], ligado_ao_item[item.id]), usa = Menor(extra, cabe);
            if (usa.Sinal() > 0) {
                recebimento.quantidade += usa;
                chega[item.id] += usa;
                ligado_ao_item[item.id] += usa;
                extra = extra - usa;
            }
        }
    }
    for (const auto& ligado : ligados) {
        const Item& item = ligado.second;
        const Decimal recebe = chega[item.id], falta = item.Saldo() - recebe;
        const wxString nome = wxString::Format(L"Pedido %s, item %s, \"%s\": ", item.pedido, item.posicao, item.descricao);
        if (falta.Sinal() < 0) {
            pendencias.push_back(nome + wxString::Format(L"só falta receber %s, e esta compra traz %s. Acerte no botão Pedidos, com a compra em digitação.", Mostrar(item.Saldo()),
                Mostrar(recebe)));
        }
        textos.push_back(nome + wxString::Format("recebe %s %s", Mostrar(recebe), item.unidade) + (falta.Sinal() > 0 ? L", e ainda falta " + Mostrar(falta) + "." : wxString(L", e fica completo.")));
    }
    return recebimentos;
}

static wxString DaCompra(ClassDatabase& database, const wxString& compra)
{
    return "u_delete IS NULL AND id_compra_item IN (SELECT id FROM compra_item WHERE u_delete IS NULL AND id_compra = " + database.Escapar(compra) + ")";
}

static std::vector<wxString> Pedidos(ClassDatabase& database, const wxString& compra)
{
    std::vector<wxString> pedidos;
    for (const auto& linha : database.Execute("SELECT DISTINCT id_pedido_compra FROM pedido_compra_item WHERE id IN (SELECT id_pedido_compra_item FROM compra_item_pedido WHERE " +
            DaCompra(database, compra) + ") ORDER BY id_pedido_compra").linhas) {
        pedidos.push_back(linha[0]);
    }
    return pedidos;
}

void ClassRecebimentoPedido::Prender(const wxString& compra)
{
    database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id IN (SELECT id_pedido_compra FROM pedido_compra_item WHERE id IN (SELECT id_pedido_compra_item FROM "
        "compra_item_pedido WHERE " + DaCompra(database, compra) + "))");
}

void ClassRecebimentoPedido::Receber(const wxString& compra, const std::vector<Recebimento>& recebimentos)
{
    for (const Recebimento& recebimento : recebimentos) {
        database.Execute("UPDATE compra_item_pedido SET quantidade_recebida = " + recebimento.quantidade.Texto(0) + ", u_edit = " + SqlUsuario() + ", ts_edit = " +
            database.SqlAgora() + " WHERE id = " + database.Escapar(recebimento.id));
    }
    for (const wxString& pedido : Pedidos(database, compra)) {
        AtualizarSituacao(pedido);
    }
}

void ClassRecebimentoPedido::Devolver(const wxString& compra)
{
    database.Execute("UPDATE compra_item_pedido SET quantidade_recebida = NULL, quantidade_devolvida = NULL, u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE " + DaCompra(database, compra));
    for (const wxString& pedido : Pedidos(database, compra)) {
        AtualizarSituacao(pedido);
    }
}

// ---- Devolucao de compra

static const wxString DAS_COMPRAS = " FROM compra_item_pedido l JOIN compra_item ci ON ci.id = l.id_compra_item JOIN compra c ON c.id = ci.id_compra AND c.situacao = 'E' "
    "JOIN pedido_compra_item i ON i.id = l.id_pedido_compra_item WHERE l.u_delete IS NULL AND ci.u_delete IS NULL AND c.u_delete IS NULL";

static wxString DaDevolucao(ClassDatabase& database, const wxString& devolucao)
{
    return "(SELECT id_compra_item FROM devolucao_compra_item WHERE id_devolucao_compra = " + database.Escapar(devolucao) + ")";
}

std::map<wxString, ClassRecebimentoPedido::Atendido> ClassRecebimentoPedido::Atendidos(const wxString& compra) const
{
    std::map<wxString, Atendido> atendidos;
    for (const auto& linha : database.Execute("SELECT l.id_compra_item, i.id_pedido_compra, SUM(l.quantidade_recebida), SUM(l.quantidade_devolvida)" + DAS_COMPRAS +
            " AND l.quantidade_recebida > 0 AND c.id = " + database.Escapar(compra) + " GROUP BY l.id_compra_item, i.id_pedido_compra ORDER BY i.id_pedido_compra").linhas) {
        Atendido& atendido = atendidos[linha[0]];
        atendido.pedidos += (atendido.pedidos.empty() ? "" : ", ") + linha[1];
        atendido.recebida += (::Ler(linha[2]) - ::Ler(linha[3])).Arredondar(CASAS);
    }
    return atendidos;
}

void ClassRecebimentoPedido::PrenderDevolucao(const wxString& devolucao)
{
    database.Execute("UPDATE pedido_compra SET ts_edit = ts_edit WHERE id IN (SELECT id_pedido_compra FROM pedido_compra_item WHERE id IN (SELECT id_pedido_compra_item FROM "
        "compra_item_pedido WHERE u_delete IS NULL AND id_compra_item IN " + DaDevolucao(database, devolucao) + "))");
}

void ClassRecebimentoPedido::Repor(const wxString& devolucao)
{
    std::map<wxString, Decimal> devolvidas; // de cada item da compra, em todas as devolucoes
    for (const auto& linha : database.Execute("SELECT d.id_compra_item, SUM(d.quantidade) FROM devolucao_compra_item d JOIN devolucao_compra v ON v.id = d.id_devolucao_compra "
            "WHERE d.u_delete IS NULL AND v.u_delete IS NULL AND v.situacao = 'E' AND d.repor = 1 AND d.id_compra_item IN " + DaDevolucao(database, devolucao) + " GROUP BY d.id_compra_item").linhas) {
        devolvidas[linha[0]] = ::Ler(linha[1]).Arredondar(CASAS);
    }
    std::set<wxString> pedidos;
    // Sai antes do pedido que recebeu por ultimo. O que passa do recebido nao era de nenhum pedido.
    for (const auto& linha : database.Execute("SELECT l.id, l.id_compra_item, i.id_pedido_compra, l.quantidade_recebida, l.quantidade_devolvida" + DAS_COMPRAS + " AND l.id_compra_item IN " +
            DaDevolucao(database, devolucao) + " ORDER BY l.id DESC").linhas) {
        Decimal& falta = devolvidas[linha[1]];
        const Decimal parte = Menor(falta, ::Ler(linha[3]).Arredondar(CASAS));
        falta = falta - parte;
        if (parte != ::Ler(linha[4])) {
            database.Execute("UPDATE compra_item_pedido SET quantidade_devolvida = " + (parte.Sinal() == 0 ? wxString("NULL") : parte.Texto(0)) + ", u_edit = " + SqlUsuario() +
                ", ts_edit = " + database.SqlAgora() + " WHERE id = " + database.Escapar(linha[0]));
            pedidos.insert(linha[2]);
        }
    }
    for (const wxString& pedido : pedidos) {
        AtualizarSituacao(pedido);
    }
}

// ---- O que falta chegar

bool ClassRecebimentoPedido::Pendente::Atrasada(void) const
{
    return !data.empty() && data < wxString(wxDateTime::Today().FormatISODate()) && em_entrada < falta;
}

std::vector<ClassRecebimentoPedido::Pendente> ClassRecebimentoPedido::Pendentes(const wxString& fornecedor, const wxString& produto) const
{
    const wxString onde = "p.u_delete IS NULL AND i.u_delete IS NULL AND p.situacao IN ('E', 'P')" + (fornecedor.empty() ? wxString() : " AND p.id_fornecedor = " + database.Escapar(fornecedor)) +
        (produto.empty() ? wxString() : " AND i.id_produto = " + database.Escapar(produto));
    std::map<wxString, std::vector<wxString>> nomes; // pelo id do item
    for (auto& linha : database.Execute("SELECT i.id, e.nome, f.nome, t.sku FROM pedido_compra_item i JOIN pedido_compra p ON p.id = i.id_pedido_compra LEFT JOIN pessoa e ON e.id = p.id_empresa "
            "LEFT JOIN pessoa f ON f.id = p.id_fornecedor LEFT JOIN produto t ON t.id = i.id_produto WHERE " + onde).linhas) {
        nomes[linha[0]] = linha;
    }
    std::vector<Pendente> pendentes;
    for (const Item& item : Ler(onde, wxString())) {
        Decimal saiu = item.cancelada + item.recebida, resta = item.Saldo(), em_entrada = item.reservada;
        const auto nome = nomes.find(item.id);
        const auto incluir = [&](const wxString& data, const Decimal& quantidade) {
            const Decimal falta = Menor(quantidade, resta);
            if (falta.Sinal() <= 0) {
                return;
            }
            Pendente pendente{ item, wxString(), wxString(), wxString(), data, falta, Menor(em_entrada, falta) };
            if (nome != nomes.end()) {
                pendente.empresa = nome->second[1];
                pendente.fornecedor = nome->second[2];
                pendente.sku = nome->second[3];
            }
            resta = resta - falta;
            em_entrada = em_entrada - pendente.em_entrada;
            pendentes.push_back(pendente);
        };
        for (const Item::Entrega& entrega : item.programadas) { // o que ja chegou cobre as primeiras
            const Decimal coberta = Menor(saiu, entrega.quantidade);
            saiu = saiu - coberta;
            incluir(entrega.data, entrega.quantidade - coberta);
        }
        incluir(item.programadas.empty() ? item.entrega_geral : item.programadas.back().data, resta);
    }
    return pendentes;
}

// O mesmo saldo de Item::Saldo().
wxString ClassRecebimentoPedido::SqlAReceber(void)
{
    const wxString saldo = "ROUND(i.quantidade_estoque - COALESCE(i.quantidade_cancelada, 0) * i.fator - COALESCE(r.recebida, 0), 3)";
    return "SELECT i.id_produto, p.id_local, SUM(" + saldo + ") AS quantidade FROM pedido_compra_item i JOIN pedido_compra p ON p.id = i.id_pedido_compra LEFT JOIN "
        "(SELECT l.id_pedido_compra_item, SUM(COALESCE(l.quantidade_recebida, 0) - COALESCE(l.quantidade_devolvida, 0)) AS recebida" + DAS_COMPRAS + " GROUP BY l.id_pedido_compra_item) r ON "
        "r.id_pedido_compra_item = i.id WHERE p.u_delete IS NULL AND i.u_delete IS NULL AND p.situacao IN ('E', 'P') AND " + saldo + " > 0 GROUP BY i.id_produto, p.id_local";
}

// ---- No pedido

std::vector<ClassRecebimentoPedido::Item> ClassRecebimentoPedido::Itens(const wxString& pedido) const
{
    return Ler("i.u_delete IS NULL AND i.id_pedido_compra = " + database.Escapar(pedido), wxString());
}

void ClassRecebimentoPedido::CompletarPedido(Json& pedido) const
{
    std::map<wxString, Item> itens;
    const wxString id = Texto(pedido, "/id");
    if (!id.empty()) {
        for (const Item& item : Itens(id)) {
            itens[item.id] = item;
        }
    }
    for (Json& registro : pedido.at("itens")) {
        const auto item = itens.find(Texto(registro, "/id"));
        registro["quantidade_recebida"] = item == itens.end() || item->second.recebida.Sinal() == 0 || item->second.fator.Sinal() <= 0 ? Json() :
            (item->second.recebida / item->second.fator).Arredondar(CASAS_PEDIDO).Json();
        ClassPedidoCompra::CalcularFalta(pedido, registro);
        if (item != itens.end() && item->second.Saldo().Sinal() == 0) { // a divisao pelo fator pode nao ser exata
            registro["quantidade_falta"] = nullptr;
        }
    }
}

void ClassRecebimentoPedido::AtualizarSituacao(const wxString& pedido)
{
    bool recebeu = false, falta = false;
    wxString situacao;
    for (const Item& item : Itens(pedido)) {
        situacao = item.situacao;
        recebeu = recebeu || item.Chegou().Sinal() > 0;
        falta = falta || item.Saldo().Sinal() > 0;
    }
    if (situacao != "E" && situacao != "P" && situacao != "R") {
        return;
    }
    const wxString nova = !recebeu ? "E" : falta ? "P" : "R";
    if (nova != situacao) {
        database.Execute("UPDATE pedido_compra SET situacao = " + database.Escapar(nova) + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + " WHERE id = " +
            database.Escapar(pedido));
    }
}

void ClassRecebimentoPedido::ConferirRevisao(const Json& antes, const Json& gravado) const
{
    std::map<wxString, Item> agora;
    for (const Item& item : Ler("i.id_pedido_compra = " + database.Escapar(Texto(gravado, "/id")), wxString())) {
        agora[item.id] = item;
    }
    const Json& itens = antes.at("itens");
    for (size_t i = 0; i < itens.size(); i++) {
        const auto achado = agora.find(Texto(itens[i], "/id"));
        if (achado == agora.end()) {
            continue;
        }
        const Item& item = achado->second;
        const Decimal presa = item.recebida + item.reservada;
        if (presa.Sinal() <= 0 && item.Chegou().Sinal() <= 0) {
            continue;
        }
        const bool mesmo = item.produto == Texto(itens[i], "/produto/id");
        const wxString unidade = mesmo ? " " + item.unidade : wxString(); // a do outro nao serve
        wxString motivo = item.Chegou().Sinal() > 0 ? wxString::Format(L"já chegaram %s%s", Mostrar(item.Chegou()), unidade) : wxString();
        if (item.devolvida.Sinal() > 0) {
            motivo += wxString::Format(L", e %s%s voltaram para o fornecedor repor", Mostrar(item.devolvida), unidade);
        }
        if (item.reservada.Sinal() > 0) {
            motivo += (motivo.empty() ? "" : ", e ") + wxString::Format(L"%s%s estão %s", Mostrar(item.reservada), unidade, NasCompras(Abertas(item.pedido, item.id)));
        }
        const wxString nome = ClassCompra::NomeDoItem(itens[i], i) + motivo;
        if (item.excluido) {
            throw CampoException(nome + L". O item não pode ser excluído. Para o que não vai mais chegar, use Mais > Cancelar.", "/itens");
        }
        if (!mesmo) {
            throw CampoException(nome + L". O produto não pode ser trocado.", "/itens");
        }
        // O que ja tinha chegado a mais nao impede de mudar o resto.
        const Decimal era = Numero(itens[i], "/quantidade_estoque");
        if ((item.pedida - item.cancelada - presa).Arredondar(CASAS).Sinal() < 0 && item.pedida < era) {
            throw CampoException(nome + L". A quantidade não pode ficar menor que isso.", "/itens");
        }
    }
}

std::vector<wxString> ClassRecebimentoPedido::Abertas(const wxString& pedido, const wxString& item) const
{
    std::vector<wxString> compras;
    for (const auto& linha : database.Execute("SELECT DISTINCT c.id FROM compra_item_pedido l JOIN compra_item ci ON ci.id = l.id_compra_item JOIN compra c ON c.id = ci.id_compra "
            "JOIN pedido_compra_item i ON i.id = l.id_pedido_compra_item WHERE l.u_delete IS NULL AND ci.u_delete IS NULL AND c.u_delete IS NULL AND c.situacao <> 'E' AND "
            "i.id_pedido_compra = " + database.Escapar(pedido) + (item.empty() ? wxString() : " AND i.id = " + database.Escapar(item)) + " ORDER BY c.id").linhas) {
        compras.push_back(linha[0]);
    }
    return compras;
}

static const wxString DAS_ENTRADAS = " FROM compra_item_pedido l JOIN compra_item ci ON ci.id = l.id_compra_item JOIN compra c ON c.id = ci.id_compra JOIN pedido_compra_item i ON "
    "i.id = l.id_pedido_compra_item LEFT JOIN produto t ON t.id = i.id_produto LEFT JOIN unidade u ON u.id = t.id_unidade WHERE l.u_delete IS NULL AND ci.u_delete IS NULL AND "
    "c.u_delete IS NULL AND i.id_pedido_compra = ";

int ClassRecebimentoPedido::QuantasEntradas(const wxString& pedido) const
{
    return static_cast<int>(std::stol(database.Execute("SELECT COUNT(DISTINCT c.id)" + DAS_ENTRADAS + database.Escapar(pedido)).linhas.at(0)[0].utf8_string()));
}

DataSet ClassRecebimentoPedido::Entradas(const wxString& pedido) const
{
    DataSet dados = database.Execute("SELECT c.id, c.situacao, c.numero, c.data_entrada, i.posicao, i.descricao, l.quantidade, l.quantidade_recebida, u.sigla" + DAS_ENTRADAS +
        database.Escapar(pedido) + " ORDER BY c.id DESC, i.posicao, l.id");
    const wxString titulos[] = { "Compra", L"Situação", "Nota", "Entrada", "Item do pedido", "Produto", "Na entrada", "Recebido", "Unidade" };
    for (size_t i = 0; i < dados.colunas.size(); i++) {
        dados.colunas[i].titulo = titulos[i];
    }
    for (std::vector<wxString>& linha : dados.linhas) {
        linha[1] = linha[1] == "E" ? L"Efetivada" : linha[1] == "F" ? L"Conferida" : linha[1] == "C" ? L"Em conferência" : L"Em digitação";
        linha[3] = DataNaTela(Json(linha[3].Left(10).utf8_string()));
        linha[6] = FormatarNumero(linha[6], 0);
        linha[7] = FormatarNumero(linha[7], 0);
    }
    return dados;
}

Json ClassRecebimentoPedido::Entrada(const ClassCadastro& cadastro, const wxString& id) const
{
    const Json pedido = ClassCadastro("pedido_compra", database).Ler(id);
    const wxString situacao = Texto(pedido, "/situacao");
    if (situacao != "E" && situacao != "P") {
        throw ERPException(situacao == "D" ? L"Este pedido ainda está em digitação. Envie ou marque como enviado antes de receber." : situacao == "C" ? L"Este pedido está cancelado." :
            L"Este pedido já foi todo recebido.");
    }
    ClassCompra regras(database);
    Json compra = cadastro.Novo();
    for (const char* campo : { "empresa", "fornecedor", "local" }) {
        compra[campo] = pedido.at(campo);
    }
    for (const char* campo : { "forma_pagamento", "condicao_pagamento", "plano_contas", "centro_custo" }) {
        compra["financeiro"][campo] = pedido.at("financeiro").at(campo);
    }
    std::map<wxString, Item> saldos;
    for (const Item& item : Itens(id)) {
        saldos[item.id] = item;
    }
    const bool atualiza_custo = regras.AtualizaCusto(Texto(compra, "/empresa/id"));
    for (const Json& do_pedido : pedido.at("itens")) {
        const Item& saldo = saldos.at(Texto(do_pedido, "/id"));
        const Decimal falta = saldo.Disponivel();
        const std::optional<ClassCompra::Produto> produto = regras.DadosDoProduto(saldo.produto);
        if (falta.Sinal() <= 0 || !produto) {
            continue;
        }
        const auto parte = [&](const char* campo) {
            const Decimal valor = Numero(do_pedido, campo);
            return valor.Sinal() == 0 ? Json() : (valor * falta / saldo.pedida).Arredondar(2).Json();
        };
        Json item = cadastro.NovoItem(Caminho("/itens"));
        item["posicao"] = compra["itens"].size() + 1;
        for (const char* campo : { "codigo_fornecedor", "unidade", "descricao", "produto", "fator", "valor_unitario" }) {
            item[campo] = do_pedido.at(campo);
        }
        item["ncm"] = produto->ncm.utf8_string();
        item["gtin"] = produto->gtin.utf8_string();
        Decimal quantidade = (falta / saldo.fator).Arredondar(CASAS_PEDIDO);
        if (quantidade * saldo.fator != falta) { // sobrou uma parte da caixa: entra na unidade do produto
            quantidade = falta;
            item["unidade"] = produto->unidade.utf8_string();
            item["codigo_fornecedor"] = ""; // o que se sabe dele e da caixa
            item["fator"] = 1;
            item["valor_unitario"] = (Numero(do_pedido, "/valor_unitario") / saldo.fator).Arredondar(10).Json();
        }
        item["quantidade"] = quantidade.Json();
        item["valor_total"] = (Numero(do_pedido, "/valor_total") * falta / saldo.pedida).Arredondar(2).Json();
        for (const char* campo : { "desconto", "frete", "seguro", "outras" }) {
            item[campo] = parte((std::string("/") + campo).c_str());
        }
        item["impostos"]["v_ipi"] = parte("/v_ipi");
        item["impostos"]["v_st"] = parte("/v_st");
        item["atualiza_custo"] = atualiza_custo && Numero(do_pedido, "/valor_total").Sinal() > 0; // o brinde nao zera o custo
        item["quantidade_estoque"] = falta.Json();
        Ligar(item, { { saldo.id, falta } });
        compra["itens"].push_back(item);
    }
    if (compra["itens"].empty()) {
        const std::vector<wxString> abertas = Abertas(id);
        throw ERPException(abertas.empty() ? wxString(L"Não há nada para receber neste pedido.") :
            L"Tudo o que falta deste pedido já está " + NasCompras(abertas) + ".");
    }
    regras.Calcular(compra);
    return compra;
}
