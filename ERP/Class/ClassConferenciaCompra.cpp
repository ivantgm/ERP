#include "ClassConferenciaCompra.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>

using Json = ClassConferenciaCompra::Json;
using Caminho = Json::json_pointer;

static const long long MAXIMO = 1000000; // acima disso, o codigo de barras foi lido no campo da quantidade

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const wxString& texto)
{
    Decimal numero;
    Decimal::Ler(texto, numero);
    return numero;
}

static wxString Mostrar(const Decimal& quantidade)
{
    return FormatarNumero(quantidade.Texto(0), 0);
}

static wxString Dia(const wxString& iso)
{
    return DataNaTela(Json(iso.Left(10).utf8_string()));
}

// Sempre igual, sem o formato do sistema: vai para o banco, e outra maquina compara com o que esta gravado.
static wxString DiaFixo(const wxString& iso)
{
    return iso.Mid(8, 2) + "/" + iso.Mid(5, 2) + "/" + iso.Left(4);
}

static wxString DiaEHora(const wxString& iso)
{
    return Dia(iso) + iso.Mid(10, 6);
}

wxString ClassConferenciaCompra::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

wxString ClassConferenciaCompra::SqlTexto(const wxString& texto) const
{
    return texto.empty() ? wxString("NULL") : database.Escapar(texto);
}

// ---- Situacao da compra

// Antes de ler: quem chegar depois espera, e le o que este gravou.
void ClassConferenciaCompra::Prender(const wxString& id, const wxString& situacao, const wxString& mensagem)
{
    database.Execute("UPDATE compra SET ts_edit = ts_edit WHERE id = " + database.Escapar(id));
    const DataSet dados = database.Execute("SELECT situacao FROM compra WHERE u_delete IS NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty() || !situacao.Contains(dados.linhas[0][0])) {
        throw ERPException(mensagem);
    }
}

void ClassConferenciaCompra::Liberar(const wxString& id, bool aproveitar)
{
    Transacao transacao(database);
    Prender(id, "D", L"Esta compra não está mais em digitação. Abra de novo para ver como ela ficou.");
    const Json compra = ClassCadastro("compra", database).Ler(id);
    const ClassCompra regras(database);
    regras.Conferir(compra);
    size_t sem_produto = 0, com_estoque = 0;
    for (const Json& item : compra.at("itens")) {
        const wxString produto = Texto(item, "/produto/id");
        sem_produto += produto.empty();
        com_estoque += !produto.empty() && regras.ControleDoProduto(produto).estoque;
        if (!produto.empty() && Decimal::DoJson(item.at("quantidade_estoque")).Sinal() <= 0) {
            throw ERPException(wxString::Format(L"A quantidade no estoque de \"%s\" é zero. Confira a quantidade e o fator antes de liberar.", Texto(item, "/descricao")));
        }
    }
    if (sem_produto > 0) {
        throw ERPException(wxString::Format(sem_produto == 1 ? L"Falta escolher o produto de %zu item. Sem ele, não dá para comparar a contagem com a nota." :
            L"Falta escolher o produto de %zu itens. Sem eles, não dá para comparar a contagem com a nota.", sem_produto));
    }
    if (com_estoque == 0) {
        throw ERPException(L"Esta compra não tem nenhum produto que controla o estoque. Não há o que conferir.");
    }
    if (!aproveitar) {
        for (const wxString& tabela : { wxString("compra_conferencia"), wxString("compra_diferenca") }) {
            database.Execute("UPDATE " + tabela + " SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() +
                " WHERE ts_delete IS NULL AND id_compra = " + database.Escapar(id));
        }
    }
    database.Execute("UPDATE compra SET situacao = 'C', u_liberacao = " + SqlUsuario() + ", ts_liberacao = " + database.SqlAgora() + " WHERE id = " + database.Escapar(id));
    transacao.Confirmar();
}

void ClassConferenciaCompra::Voltar(const wxString& id)
{
    Transacao transacao(database);
    Prender(id, "CF", L"Esta compra não está mais na conferência. Abra de novo para ver como ela ficou.");
    database.Execute("UPDATE compra SET situacao = 'D', u_liberacao = NULL, ts_liberacao = NULL, u_conferencia = NULL, ts_conferencia = NULL WHERE id = " +
        database.Escapar(id));
    transacao.Confirmar();
}

wxString ClassConferenciaCompra::Quem(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT u_liberacao, ts_liberacao, u_conferencia, ts_conferencia FROM compra WHERE id = " + database.Escapar(id));
    wxString texto;
    if (!dados.linhas.empty() && !dados.linhas[0][1].empty()) {
        texto = wxString::Format(L"Liberada por %s em %s.", ClassUsuario(database).Nome(dados.linhas[0][0]), DiaEHora(dados.linhas[0][1]));
    }
    if (!dados.linhas.empty() && !dados.linhas[0][3].empty()) {
        texto += wxString::Format(L" Conferida por %s em %s.", ClassUsuario(database).Nome(dados.linhas[0][2]), DiaEHora(dados.linhas[0][3]));
    }
    return texto;
}

size_t ClassConferenciaCompra::QuantasLeituras(const wxString& id) const
{
    long quantas = 0;
    database.Execute("SELECT COUNT(*) FROM compra_conferencia WHERE ts_delete IS NULL AND id_compra = " + database.Escapar(id)).linhas[0][0].ToLong(&quantas);
    return quantas;
}

// ---- Contagem

ClassConferenciaCompra::Lido ClassConferenciaCompra::DoProduto(const wxString& produto) const
{
    const DataSet dados = database.Execute("SELECT p.sku, p.nome, u.sigla, p.tipo, p.u_delete FROM produto p LEFT JOIN unidade u ON u.id = p.id_unidade WHERE p.id = " +
        database.Escapar(produto));
    if (dados.linhas.empty() || !dados.linhas[0][4].empty()) {
        throw ERPException(L"Este produto foi excluído.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    if (linha[3] == "K" || linha[3] == "C") {
        throw ERPException(wxString::Format(L"\"%s\" é um kit ou um composto, que não tem estoque próprio. Conte os produtos que fazem parte dele.", linha[1]));
    }
    const ClassCompra::Controle controle = ClassCompra(database).ControleDoProduto(produto);
    if (!controle.estoque) {
        throw ERPException(wxString::Format(L"\"%s\" não controla estoque, e não precisa ser contado.", linha[1]));
    }
    Lido lido;
    lido.produto = produto;
    lido.sku = linha[0];
    lido.nome = linha[1];
    lido.unidade = linha[2];
    lido.controle = controle.lote;
    return lido;
}

ClassConferenciaCompra::Lido ClassConferenciaCompra::Ler(const wxString& codigo) const
{
    const wxString valor = database.Escapar(codigo);
    wxString sql = "SELECT id, '', 1, nome FROM produto WHERE u_delete IS NULL AND (gtin = " + valor + " OR codigo_barras = " + valor + " OR " +
        database.SqlMinusculas("sku") + " = " + database.SqlMinusculas(valor);
    long numero = 0;
    if (codigo.length() < 10 && codigo.ToLong(&numero) && numero > 0) {
        sql += wxString::Format(" OR id = %ld", numero);
    }
    const DataSet dados = database.Execute(sql + ") UNION ALL SELECT p.id, u.sigla, e.fator, p.nome FROM produto_embalagem e JOIN produto p ON p.id = e.id_produto "
        "JOIN unidade u ON u.id = e.id_unidade WHERE e.u_delete IS NULL AND p.u_delete IS NULL AND (e.gtin = " + valor + " OR e.codigo_barras = " + valor + ")");
    if (dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"Nenhum produto tem o código \"%s\". Confira, ou use Procurar para achar pelo nome.", codigo));
    }
    if (dados.linhas.size() > 1) {
        wxString nomes;
        for (const std::vector<wxString>& linha : dados.linhas) {
            nomes += "\n- " + linha[3] + (linha[1].empty() ? wxString() : " (" + linha[1] + " com " + Mostrar(Numero(linha[2])) + ")");
        }
        throw ERPException(wxString::Format(L"O código \"%s\" é de mais de um:\n%s\n\nUse Procurar para escolher o produto.", codigo, nomes));
    }
    Lido lido = DoProduto(dados.linhas[0][0]);
    lido.embalagem = dados.linhas[0][1];
    lido.fator = Numero(dados.linhas[0][2]);
    return lido;
}

void ClassConferenciaCompra::Registrar(const wxString& id, const Leitura& leitura)
{
    const Lido lido = DoProduto(leitura.produto);
    if (leitura.quantidade.Sinal() <= 0) {
        throw ERPException(L"A quantidade precisa ser maior que zero.");
    }
    if (leitura.quantidade > Decimal(MAXIMO)) {
        throw ERPException(L"Esta quantidade é grande demais. Confira se o código de barras não foi lido no campo dela.");
    }
    const bool controla = lido.controle != "N";
    const wxString lote = controla ? leitura.lote : wxString(), validade = controla ? leitura.validade : wxString();
    if (lido.controle == "L" && lote.empty()) {
        throw ERPException(wxString::Format(L"\"%s\" controla o lote. Digite o número que está na mercadoria.", lido.nome));
    }
    if (lido.controle == "V" && validade.empty()) {
        throw ERPException(wxString::Format(L"\"%s\" controla a validade. Digite a que está na mercadoria.", lido.nome));
    }
    Transacao transacao(database);
    Prender(id, "C", L"Esta compra não está mais em conferência. A leitura não foi gravada.");
    if (!lote.empty() && !validade.empty()) {
        const DataSet outra = database.Execute("SELECT validade FROM compra_conferencia WHERE ts_delete IS NULL AND id_compra = " + database.Escapar(id) +
            " AND id_produto = " + database.Escapar(leitura.produto) + " AND " + database.SqlMinusculas("lote") + " = " + database.SqlMinusculas(database.Escapar(lote)) +
            " AND validade IS NOT NULL AND validade <> " + database.Escapar(validade) + " LIMIT 1");
        if (!outra.linhas.empty()) {
            throw ERPException(wxString::Format(L"O lote \"%s\" já foi contado com a validade %s. Confira na mercadoria. Se a outra estiver errada, exclua a leitura dela antes.",
                lote, Dia(outra.linhas[0][0])));
        }
    }
    database.Execute("INSERT INTO compra_conferencia(id_compra, id_produto, codigo, lote, validade, quantidade, u_insert, ts_insert) VALUES(" + database.Escapar(id) +
        ", " + database.Escapar(leitura.produto) + ", " + SqlTexto(leitura.codigo.Left(60)) + ", " + SqlTexto(lote) + ", " + SqlTexto(validade) + ", " +
        leitura.quantidade.Texto(0) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
    transacao.Confirmar();
}

void ClassConferenciaCompra::Excluir(const wxString& id, const wxString& leitura)
{
    Transacao transacao(database);
    Prender(id, "C", L"Esta compra não está mais em conferência. A leitura não foi excluída.");
    database.Execute("UPDATE compra_conferencia SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE ts_delete IS NULL AND id_compra = " +
        database.Escapar(id) + " AND id = " + database.Escapar(leitura));
    transacao.Confirmar();
}

std::vector<ClassConferenciaCompra::Leitura> ClassConferenciaCompra::Leituras(const wxString& id) const
{
    std::vector<Leitura> leituras;
    for (const auto& linha : database.Execute("SELECT c.id, c.id_produto, c.codigo, c.lote, c.validade, c.quantidade, p.nome, u.sigla, q.nome, c.ts_insert "
            "FROM compra_conferencia c JOIN produto p ON p.id = c.id_produto LEFT JOIN unidade u ON u.id = p.id_unidade LEFT JOIN usuario q ON q.id = c.u_insert "
            "WHERE c.ts_delete IS NULL AND c.id_compra = " + database.Escapar(id) + " ORDER BY c.id DESC").linhas) {
        leituras.push_back({ linha[0], linha[1], linha[2], linha[3], linha[4].Left(10), Numero(linha[5]), linha[6], linha[7], linha[8], DiaEHora(linha[9]) });
    }
    return leituras;
}

std::vector<wxString> ClassConferenciaCompra::Recontar(const wxString& id) const
{
    std::vector<wxString> nomes;
    for (const auto& linha : database.Execute("SELECT p.nome FROM compra_diferenca d JOIN produto p ON p.id = d.id_produto WHERE d.ts_delete IS NULL AND d.solucao = 'R' "
            "AND d.id_compra = " + database.Escapar(id) + " ORDER BY p.nome").linhas) {
        nomes.push_back(linha[0]);
    }
    return nomes;
}

// ---- Comparacao

// Junta ao que ja houver do mesmo lote. Sem o numero, o lote e a validade.
template<class TLote>
static void Juntar(std::vector<TLote>& lotes, const TLote& novo)
{
    for (TLote& lote : lotes) {
        if (novo.lote.empty() ? lote.lote.empty() && lote.validade == novo.validade : lote.lote.Lower() == novo.lote.Lower()) {
            lote.quantidade += novo.quantidade;
            lote.validade = lote.validade.empty() ? novo.validade : lote.validade;
            lote.fabricacao = lote.fabricacao.empty() ? novo.fabricacao : lote.fabricacao;
            return;
        }
    }
    lotes.push_back(novo);
}

std::vector<ClassConferenciaCompra::Produto> ClassConferenciaCompra::Comparar(const Json& compra) const
{
    const ClassCompra regras(database);
    std::vector<Produto> produtos;
    const auto procurar = [&](const wxString& id) {
        return std::find_if(produtos.begin(), produtos.end(), [&](const Produto& outro) { return outro.diferenca.produto == id; });
    };
    const auto incluir = [&](const wxString& id, bool na_nota) { // mesmo excluido ou mudado depois
        const DataSet dados = database.Execute("SELECT p.sku, p.nome, u.sigla FROM produto p LEFT JOIN unidade u ON u.id = p.id_unidade WHERE p.id = " + database.Escapar(id));
        Produto produto;
        produto.diferenca.produto = id;
        produto.diferenca.sku = dados.linhas.at(0)[0];
        produto.diferenca.nome = dados.linhas[0][1];
        produto.diferenca.unidade = dados.linhas[0][2];
        produto.diferenca.na_nota = na_nota;
        produto.controle = regras.ControleDoProduto(id).lote;
        return produtos.insert(produtos.end(), produto);
    };
    for (const Json& item : compra.at("itens")) {
        const wxString id = Texto(item, "/produto/id");
        if (id.empty() || !regras.ControleDoProduto(id).estoque) {
            continue;
        }
        auto produto = procurar(id);
        if (produto == produtos.end()) {
            produto = incluir(id, true);
        }
        const Decimal quantidade = Decimal::DoJson(item.at("quantidade_estoque"));
        produto->diferenca.nota += quantidade;
        if (produto->controle == "N") {
            continue;
        }
        Decimal soma;
        for (const Json& lote : item.at("lotes")) {
            const Lote novo{ Texto(lote, "/lote"), Texto(lote, "/fabricacao"), Texto(lote, "/validade"), Decimal::DoJson(lote.at("quantidade")) };
            soma += novo.quantidade;
            produto->sem_lotes = produto->sem_lotes || (produto->controle == "V" ? novo.validade : novo.lote).empty();
            Juntar(produto->nota, novo);
        }
        produto->sem_lotes = produto->sem_lotes || soma != quantidade;
    }
    const std::vector<Leitura> leituras = Leituras(Texto(compra, "/id"));
    for (auto leitura = leituras.rbegin(); leitura != leituras.rend(); ++leitura) { // na ordem em que foram contadas
        auto produto = procurar(leitura->produto);
        if (produto == produtos.end()) {
            produto = incluir(leitura->produto, false);
        }
        produto->diferenca.contado += leitura->quantidade;
        if (produto->controle != "N") {
            Juntar(produto->contados, Lote{ leitura->lote, wxString(), leitura->validade, leitura->quantidade });
        }
    }
    for (Produto& produto : produtos) {
        Comparar(produto);
    }
    return produtos;
}

static wxString FaltaOuSobra(const Decimal& nota, const Decimal& contado)
{
    return nota == contado ? wxString() : wxString::Format(contado < nota ? L"Faltam %s" : L"Sobram %s", Mostrar(contado < nota ? nota - contado : contado - nota));
}

void ClassConferenciaCompra::Comparar(Produto& produto) const
{
    Diferenca& diferenca = produto.diferenca;
    bool outro_lote = false;
    if (!diferenca.na_nota) {
        diferenca.recomendada = "N";
        if (produto.contados.empty()) {
            diferenca.linhas.push_back({ wxString(), wxString(), Decimal(), diferenca.contado, L"Não está na nota" });
        }
        for (const Lote& lote : produto.contados) {
            diferenca.linhas.push_back({ lote.lote, lote.validade, Decimal(), lote.quantidade, L"Não está na nota" });
        }
        return;
    }
    if (produto.controle == "N" || produto.sem_lotes) { // sem os lotes da nota, so da para comparar o total
        if (diferenca.nota != diferenca.contado) {
            diferenca.linhas.push_back({ wxString(), wxString(), diferenca.nota, diferenca.contado, FaltaOuSobra(diferenca.nota, diferenca.contado) });
        }
    }
    else {
        // Quem controla so a validade pode nao ter digitado o numero, que a nota traz: o lote e o da mesma validade.
        std::vector<Lote> contados;
        for (const Lote& contado : produto.contados) {
            Decimal resta = contado.quantidade;
            if (contado.lote.empty()) {
                for (const Lote& nota : produto.nota) {
                    if (!nota.lote.empty() && nota.validade == contado.validade && resta.Sinal() > 0) {
                        Decimal ja;
                        for (const Lote& outro : produto.contados) {
                            ja += outro.lote.Lower() == nota.lote.Lower() ? outro.quantidade : Decimal();
                        }
                        const Decimal cabe = nota.quantidade - ja, parte = cabe < resta ? cabe : resta;
                        if (parte.Sinal() > 0) {
                            Juntar(contados, Lote{ nota.lote, nota.fabricacao, nota.validade, parte });
                            resta = resta - parte;
                        }
                    }
                }
            }
            if (resta.Sinal() > 0) {
                Juntar(contados, Lote{ contado.lote, contado.fabricacao, contado.validade, resta });
            }
        }
        produto.contados = contados;
        std::vector<bool> usados(contados.size(), false);
        for (const Lote& nota : produto.nota) {
            const Lote* contado = nullptr;
            for (size_t i = 0; i < contados.size() && !contado; i++) {
                const bool igual = nota.lote.empty() || contados[i].lote.empty() ? nota.validade == contados[i].validade : nota.lote.Lower() == contados[i].lote.Lower();
                if (!usados[i] && igual) {
                    usados[i] = true;
                    contado = &produto.contados[i];
                    Lote& completo = produto.contados[i]; // o que nao foi digitado vem da nota
                    completo.lote = completo.lote.empty() ? nota.lote : completo.lote;
                    completo.validade = completo.validade.empty() ? nota.validade : completo.validade;
                    completo.fabricacao = nota.validade == completo.validade ? nota.fabricacao : wxString();
                }
            }
            if (!contado) {
                outro_lote = true;
                diferenca.linhas.push_back({ nota.lote, nota.validade, nota.quantidade, Decimal(), L"Este lote não foi contado" });
                continue;
            }
            wxString situacao = FaltaOuSobra(nota.quantidade, contado->quantidade);
            if (!nota.validade.empty() && nota.validade != contado->validade) {
                outro_lote = true;
                situacao += (situacao.empty() ? "" : ". ") + wxString::Format(L"A validade na nota é %s", DiaFixo(nota.validade));
            }
            if (!situacao.empty()) {
                diferenca.linhas.push_back({ contado->lote, contado->validade, nota.quantidade, contado->quantidade, situacao });
            }
        }
        for (size_t i = 0; i < contados.size(); i++) {
            if (!usados[i]) {
                outro_lote = true;
                diferenca.linhas.push_back({ contados[i].lote, contados[i].validade, Decimal(), contados[i].quantidade, L"Este lote não está na nota" });
            }
        }
    }
    // O que sobrou nao entra sozinho. Com o lote trocado, a nota tambem nao serve.
    diferenca.recomendada = !(diferenca.contado > diferenca.nota) ? "C" : outro_lote || produto.sem_lotes ? "" : "N";
}

static wxString Descricao(const ClassConferenciaCompra::Diferenca& diferenca)
{
    wxString texto;
    for (const ClassConferenciaCompra::Linha& linha : diferenca.linhas) {
        texto += (texto.empty() ? "" : "; ") + (linha.lote.empty() ? wxString() : wxString::Format(L"lote \"%s\", ", linha.lote)) +
            (linha.validade.empty() ? wxString() : "validade " + DiaFixo(linha.validade) + ", ") + wxString::Format(L"na nota %s, contado %s (%s)", Mostrar(linha.nota),
                Mostrar(linha.contado), linha.situacao);
    }
    return texto;
}

// Uma solucao so vale para a diferenca que a pessoa viu.
void ClassConferenciaCompra::LerSolucoes(const wxString& id, std::vector<Produto>& produtos) const
{
    for (const auto& linha : database.Execute("SELECT id_produto, descricao, solucao FROM compra_diferenca WHERE ts_delete IS NULL AND solucao IN ('C', 'N') AND id_compra = " +
            database.Escapar(id)).linhas) {
        for (Produto& produto : produtos) {
            if (produto.diferenca.produto == linha[0] && !produto.diferenca.linhas.empty() && Descricao(produto.diferenca) == linha[1]) {
                produto.diferenca.solucao = linha[2];
            }
        }
    }
}

std::vector<ClassConferenciaCompra::Diferenca> ClassConferenciaCompra::Diferencas(const wxString& id) const
{
    std::vector<Produto> produtos = Comparar(ClassCadastro("compra", database).Ler(id));
    LerSolucoes(id, produtos);
    std::vector<Diferenca> diferencas;
    for (const Produto& produto : produtos) {
        if (!produto.diferenca.linhas.empty()) {
            diferencas.push_back(produto.diferenca);
        }
    }
    return diferencas;
}

void ClassConferenciaCompra::GravarDiferencas(const wxString& id, const std::vector<Diferenca>& diferencas)
{
    wxString ficam;
    for (const Diferenca& diferenca : diferencas) {
        const DataSet atual = database.Execute("SELECT id, descricao, solucao FROM compra_diferenca WHERE ts_delete IS NULL AND id_compra = " + database.Escapar(id) +
            " AND id_produto = " + database.Escapar(diferenca.produto));
        const wxString descricao = Descricao(diferenca);
        if (!atual.linhas.empty() && atual.linhas[0][1] == descricao && atual.linhas[0][2] == diferenca.solucao) {
            ficam += ", " + atual.linhas[0][0];
            continue;
        }
        if (!atual.linhas.empty() && atual.linhas[0][1] == descricao) {
            database.Execute("UPDATE compra_diferenca SET solucao = " + SqlTexto(diferenca.solucao) + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() +
                " WHERE id = " + atual.linhas[0][0]);
            ficam += ", " + atual.linhas[0][0];
            continue;
        }
        database.Execute("INSERT INTO compra_diferenca(id_compra, id_produto, descricao, quantidade_nota, quantidade_contada, solucao, u_insert, ts_insert) VALUES(" +
            database.Escapar(id) + ", " + database.Escapar(diferenca.produto) + ", " + database.Escapar(descricao) + ", " + diferenca.nota.Texto(0) + ", " +
            diferenca.contado.Texto(0) + ", " + SqlTexto(diferenca.solucao) + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
        ficam += wxString::Format(", %lld", database.UltimoId());
    }
    database.Execute("UPDATE compra_diferenca SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + " WHERE ts_delete IS NULL AND id_compra = " +
        database.Escapar(id) + " AND id NOT IN (0" + ficam + ")");
}

std::vector<ClassConferenciaCompra::Diferenca> ClassConferenciaCompra::Concluir(const wxString& id)
{
    Transacao transacao(database);
    Prender(id, "C", L"Esta compra não está mais em conferência. Outra pessoa pode ter concluído.");
    const std::vector<Diferenca> diferencas = Diferencas(id);
    GravarDiferencas(id, diferencas);
    database.Execute("UPDATE compra SET situacao = 'F', u_conferencia = " + SqlUsuario() + ", ts_conferencia = " + database.SqlAgora() + " WHERE id = " + database.Escapar(id));
    transacao.Confirmar();
    return diferencas;
}

void ClassConferenciaCompra::Resolver(const wxString& id, const std::vector<wxString>& produtos, const wxString& solucao)
{
    Transacao transacao(database);
    Prender(id, "F", L"A conferência desta compra mudou. Abra de novo para ver como ela ficou.");
    std::vector<Diferenca> diferencas = Diferencas(id);
    for (Diferenca& diferenca : diferencas) {
        if (std::find(produtos.begin(), produtos.end(), diferenca.produto) == produtos.end()) {
            continue;
        }
        if (!diferenca.na_nota && solucao == "C") {
            throw ERPException(wxString::Format(L"\"%s\" não está na nota, e não entra no estoque por esta compra: falta o custo dele. Fique com a nota, e devolva ao fornecedor "
                L"ou lance a entrada em Movimentos de estoque.", diferenca.nome));
        }
        diferenca.solucao = solucao;
    }
    GravarDiferencas(id, diferencas);
    transacao.Confirmar();
}

void ClassConferenciaCompra::ContarDeNovo(const wxString& id, const std::vector<wxString>& produtos)
{
    Transacao transacao(database);
    Prender(id, "F", L"A conferência desta compra mudou. Abra de novo para ver como ela ficou.");
    GravarDiferencas(id, Diferencas(id)); // para haver a linha de todas
    for (const wxString& produto : produtos) {
        const wxString deste = " WHERE ts_delete IS NULL AND id_compra = " + database.Escapar(id) + " AND id_produto = " + database.Escapar(produto);
        database.Execute("UPDATE compra_conferencia SET u_delete = " + SqlUsuario() + ", ts_delete = " + database.SqlAgora() + deste);
        database.Execute("UPDATE compra_diferenca SET solucao = 'R', u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + deste);
    }
    database.Execute("UPDATE compra SET situacao = 'C', u_conferencia = NULL, ts_conferencia = NULL WHERE id = " + database.Escapar(id));
    transacao.Confirmar();
}

// ---- Entrada no estoque

// Reparte o que foi contado entre os itens do produto: cada um fica antes com os lotes que a nota da a ele, depois completa
// a quantidade com os outros, e o que sobrar vai para o ultimo.
void ClassConferenciaCompra::Distribuir(Json& compra, const Produto& produto) const
{
    struct Parte
    {
        Json* item;
        Decimal falta;
        std::vector<Lote> lotes;
        Decimal total;
    };
    std::vector<Parte> partes;
    for (Json& item : compra.at("itens")) {
        if (Texto(item, "/produto/id") == produto.diferenca.produto) {
            partes.push_back({ &item, Decimal::DoJson(item.at("quantidade_estoque")), {}, Decimal() });
        }
    }
    const bool por_lote = produto.controle != "N";
    std::vector<Lote> restam = produto.contados;
    if (!por_lote) {
        restam = { Lote{ wxString(), wxString(), wxString(), produto.diferenca.contado } };
    }
    const auto passar = [](Parte& parte, Lote& lote, const Decimal& quantidade) {
        if (quantidade.Sinal() > 0) {
            Juntar(parte.lotes, Lote{ lote.lote, lote.fabricacao, lote.validade, quantidade });
            parte.total += quantidade;
            parte.falta = parte.falta - quantidade;
            lote.quantidade = lote.quantidade - quantidade;
        }
    };
    const auto menor = [](const Decimal& um, const Decimal& outro) { return um < outro ? um : outro; };
    for (Parte& parte : partes) {
        for (const Json& da_nota : parte.item->at("lotes")) {
            for (Lote& lote : restam) {
                const wxString numero = Texto(da_nota, "/lote");
                if (por_lote && (numero.empty() ? lote.validade == Texto(da_nota, "/validade") : lote.lote.Lower() == numero.Lower())) {
                    passar(parte, lote, menor(menor(lote.quantidade, Decimal::DoJson(da_nota.at("quantidade"))), parte.falta));
                }
            }
        }
    }
    for (Parte& parte : partes) {
        for (Lote& lote : restam) {
            passar(parte, lote, menor(lote.quantidade, parte.falta));
        }
    }
    for (Lote& lote : restam) {
        passar(partes.back(), lote, lote.quantidade);
    }
    for (Parte& parte : partes) {
        (*parte.item)["quantidade_estoque"] = parte.total.Json();
        if (por_lote) {
            Json lotes = Json::array();
            const auto data = [](const wxString& texto) { return texto.empty() ? Json() : Json(texto.utf8_string()); };
            for (const Lote& lote : parte.lotes) {
                lotes.push_back({ { "lote", lote.lote.utf8_string() }, { "fabricacao", data(lote.fabricacao) }, { "validade", data(lote.validade) },
                    { "quantidade", lote.quantidade.Json() } });
            }
            (*parte.item)["lotes"] = lotes;
        }
    }
}

Json ClassConferenciaCompra::Entrada(const Json& compra, std::vector<wxString>& avisos) const
{
    std::vector<Produto> produtos = Comparar(compra);
    LerSolucoes(Texto(compra, "/id"), produtos);
    Json entrada = compra;
    size_t abertas = 0;
    for (const Produto& produto : produtos) {
        const Diferenca& diferenca = produto.diferenca;
        if (diferenca.linhas.empty()) {
            if (produto.controle != "N") { // com o que a contagem completou, ou com todos os lotes dela
                Distribuir(entrada, produto);
            }
            continue;
        }
        if (diferenca.solucao.empty()) {
            abertas++;
            continue;
        }
        if (diferenca.solucao == "C") {
            Distribuir(entrada, produto);
        }
        avisos.push_back(wxString::Format(L"\"%s\": %s. %s", diferenca.nome, Descricao(diferenca), !diferenca.na_nota ? wxString(L"Não entra no estoque.") :
            wxString::Format(diferenca.solucao == "C" ? L"Entra a contagem: %s." : L"Entra o que está na nota: %s.",
                Mostrar(diferenca.solucao == "C" ? diferenca.contado : diferenca.nota))));
    }
    if (abertas > 0) {
        throw ERPException(abertas == 1 ? wxString(L"Falta resolver 1 diferença da conferência. Clique em Conferência.") :
            wxString::Format(L"Falta resolver %zu diferenças da conferência. Clique em Conferência.", abertas));
    }
    return entrada;
}
