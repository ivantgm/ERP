#include "ClassCompra.h"
#include "ClassFinanceiro.h"
#include "ClassNotaFiscal.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/tokenzr.h>
#include <algorithm>
#include <map>
#include <set>

using Json = ClassCompra::Json;
using Caminho = Json::json_pointer;

static const int CASAS_CUSTO = 4;

// Os valores que existem na nota, em "valores", e em cada item.
struct Valor
{
    std::string na_nota;
    Caminho no_item;
    bool diminui = false;
};
static const std::vector<Valor>& Valores(void)
{
    static const std::vector<Valor> lista = {
        { "v_desconto", Caminho("/desconto"), true }, { "v_frete", Caminho("/frete") }, { "v_seguro", Caminho("/seguro") },
        { "v_outras", Caminho("/outras") }, { "v_ipi", Caminho("/impostos/v_ipi") }, { "v_st", Caminho("/impostos/v_st") },
        { "v_fcp_st", Caminho("/impostos/v_fcp_st") }, { "v_ibs", Caminho("/impostos/v_ibs") }, { "v_cbs", Caminho("/impostos/v_cbs") },
        { "v_is", Caminho("/impostos/v_is") } };
    return lista;
}

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const Caminho& campo)
{
    return Decimal::DoJson(registro.at(campo));
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Numero(registro, Caminho(campo));
}

static Json OuVazio(const Decimal& valor)
{
    return valor.Sinal() == 0 ? Json() : valor.Json();
}

// ---- Contas

// Nomes separados por virgula, em "rateados" da nota e em "mudou" do item.
static std::set<std::string> LerNomes(const Json& texto)
{
    std::set<std::string> nomes;
    wxStringTokenizer partes(TextoDoJson(texto), ",");
    while (partes.HasMoreTokens()) {
        nomes.insert(partes.GetNextToken().utf8_string());
    }
    return nomes;
}

static Json JuntarNomes(const std::set<std::string>& nomes)
{
    std::string texto;
    for (const std::string& nome : nomes) {
        texto += (texto.empty() ? "" : ",") + nome;
    }
    return texto;
}

bool ClassCompra::MudouNaNota(Json& compra, const Caminho& campo)
{
    for (const Valor& valor : Valores()) {
        if (campo != Caminho("/valores/" + valor.na_nota)) {
            continue;
        }
        std::set<std::string> rateados = LerNomes(compra.at("rateados"));
        if (TextoDoJson(compra.at(campo)).empty()) { // apagou: a parte que ele tinha dado a cada item sai junto
            rateados.erase(valor.na_nota);
            for (Json& item : compra.at("itens")) {
                item[valor.no_item] = nullptr;
            }
        }
        else {
            rateados.insert(valor.na_nota);
        }
        compra["rateados"] = JuntarNomes(rateados);
        return true;
    }
    return false;
}

bool ClassCompra::MudouNoItem(Json& item, const Caminho& campo)
{
    for (const Valor& valor : Valores()) {
        if (campo == valor.no_item) {
            std::set<std::string> nomes = LerNomes(item.at("mudou"));
            nomes.insert(valor.na_nota);
            item["mudou"] = JuntarNomes(nomes);
            return true;
        }
    }
    return false;
}

// A parte de cada item, conforme o valor total. O que se arredonda em um vai para o seguinte, e a soma e sempre
// igual ao da nota.
static std::vector<Decimal> Dividir(const Json& itens, const Decimal& total)
{
    std::vector<Decimal> partes;
    Decimal soma, acumulado, dividido;
    for (const Json& item : itens) {
        soma += Numero(item, "/valor_total");
    }
    for (size_t i = 0; i < itens.size(); i++) {
        acumulado += Numero(itens[i], "/valor_total");
        const Decimal ate_aqui = (i + 1 == itens.size() ? total : soma > 0 ? total * acumulado / soma : Decimal()).Arredondar(2);
        partes.push_back(ate_aqui - dividido);
        dividido = ate_aqui;
    }
    return partes;
}

void ClassCompra::LerMarcas(const wxString& empresa)
{
    if (empresa == empresa_lida && !empresa.empty()) {
        return;
    }
    const DataSet dados = database.Execute("SELECT compra_desconto, compra_frete, compra_seguro, compra_outras, compra_frete_a_parte, compra_ipi, compra_st, "
        "compra_is, compra_ibs_cbs, compra_icms_credito, compra_pis_cofins_credito FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    const auto marca = [&](size_t coluna, bool sem_empresa) { return dados.linhas.empty() ? sem_empresa : dados.linhas[0][coluna] == "1"; };
    marcas = { marca(0, true), marca(1, true), marca(2, true), marca(3, true), marca(4, true), marca(5, true), marca(6, true), marca(7, true),
        marca(8, true), marca(9, false), marca(10, false) }; // ainda sem a empresa, como no Simples
    empresa_lida = empresa;
}

Json ClassCompra::Custo(const Json& item, const Decimal& frete_a_parte) const
{
    const Decimal quantidade = Numero(item, "/quantidade_estoque");
    if (quantidade.Sinal() <= 0 || Texto(item, "/valor_total").empty()) {
        return Json();
    }
    Decimal custo = Numero(item, "/valor_total");
    const auto somar = [&](bool marcado, const Decimal& valor) { custo += marcado ? valor : Decimal(); };
    somar(marcas.desconto, -Numero(item, "/desconto"));
    somar(marcas.frete, Numero(item, "/frete"));
    somar(marcas.seguro, Numero(item, "/seguro"));
    somar(marcas.outras, Numero(item, "/outras"));
    somar(marcas.frete_a_parte, frete_a_parte);
    somar(marcas.ipi, Numero(item, "/impostos/v_ipi"));
    somar(marcas.st, Numero(item, "/impostos/v_st") + Numero(item, "/impostos/v_fcp_st"));
    somar(marcas.is, Numero(item, "/impostos/v_is"));
    somar(marcas.ibs_cbs, Numero(item, "/impostos/v_ibs") + Numero(item, "/impostos/v_cbs"));
    somar(marcas.icms_credito, -Numero(item, "/impostos/v_icms"));
    somar(marcas.pis_cofins_credito, -(Numero(item, "/impostos/v_pis") + Numero(item, "/impostos/v_cofins")));
    return custo.Sinal() < 0 ? Json(0) : (custo / quantidade).Arredondar(CASAS_CUSTO).Json();
}

void ClassCompra::Calcular(Json& compra)
{
    LerMarcas(Texto(compra, "/empresa/id"));
    Json& itens = compra.at("itens");
    Json& valores = compra.at("valores");
    std::set<std::string> rateados = LerNomes(compra.at("rateados"));
    Decimal produtos;
    for (Json& item : itens) {
        for (const std::string& nome : LerNomes(item.at("mudou"))) {
            rateados.erase(nome);
        }
        item["mudou"] = "";
        if (Texto(item, "/valor_total").empty()) {
            item["valor_total"] = ClassNotaFiscal::TotalDoItem(item.at("quantidade"), item.at("valor_unitario"));
        }
        const Decimal quantidade = (Numero(item, "/quantidade") * Numero(item, "/fator")).Arredondar(3);
        item["quantidade_estoque"] = OuVazio(quantidade);
        produtos += Numero(item, "/valor_total");
    }

    compra["rateados"] = JuntarNomes(rateados);
    Decimal total = produtos;
    for (const Valor& valor : Valores()) {
        Decimal soma;
        if (rateados.count(valor.na_nota) > 0) {
            soma = Decimal::DoJson(valores.at(valor.na_nota));
            const std::vector<Decimal> partes = Dividir(itens, soma);
            for (size_t i = 0; i < itens.size(); i++) {
                itens[i][valor.no_item] = OuVazio(partes[i]);
            }
        }
        else {
            for (const Json& item : itens) {
                soma += Numero(item, valor.no_item);
            }
            valores[valor.na_nota] = OuVazio(soma);
        }
        total += valor.diminui ? -soma : soma;
    }
    valores["v_produtos"] = produtos.Arredondar(2).Json();
    valores["v_total"] = total.Arredondar(2).Json();

    const std::vector<Decimal> frete = Dividir(itens, Decimal::DoJson(valores.at("frete_a_parte")));
    for (size_t i = 0; i < itens.size(); i++) {
        if (itens[i].at("custo_digitado") != true) {
            itens[i]["custo_unitario"] = Custo(itens[i], frete[i]);
        }
    }
}

void ClassCompra::CalcularItem(Json compra, Json& item)
{
    Json& itens = compra.at("itens");
    const Json& posicao = item.at("posicao");
    auto este = std::find_if(itens.begin(), itens.end(), [&](const Json& outro) { return !posicao.is_null() && outro.at("posicao") == posicao; });
    if (este == itens.end()) {
        itens.push_back(item);
        este = itens.end() - 1;
    }
    else {
        *este = item;
    }
    const size_t indice = este - itens.begin();
    const Json mudou = item.at("mudou"); // continua ate ele ser salvo
    Calcular(compra);
    item = compra.at("itens").at(indice);
    item["mudou"] = mudou;
}

// ---- Conferencias

std::optional<ClassCompra::Chave> ClassCompra::LerChave(const wxString& chave)
{
    if (!ClassNotaFiscal::ChaveValida(chave)) {
        return std::nullopt;
    }
    const auto sem_zeros = [](const wxString& texto) { // "000" e a serie 0
        long long numero = 0;
        return texto.ToLongLong(&numero) ? wxString::Format("%lld", numero) : texto;
    };
    wxString documento = chave.Mid(6, 14);
    const wxString serie = sem_zeros(chave.Mid(22, 3));
    long numero_serie = 0;
    if (serie.ToLong(&numero_serie) && numero_serie >= 920 && numero_serie <= 969) { // emitida por CPF, com zeros na frente
        documento = documento.Mid(3);
    }
    return Chave{ chave.Mid(20, 2), serie, sem_zeros(chave.Mid(25, 9)), documento };
}

wxString ClassCompra::FornecedorDoDocumento(const wxString& documento) const
{
    const DataSet dados = database.Execute("SELECT f.id_pessoa FROM fornecedor f JOIN pessoa p ON p.id = f.id_pessoa WHERE f.u_delete IS NULL AND p.cpf_cnpj = " +
        database.Escapar(documento) + " LIMIT 2");
    return dados.linhas.size() == 1 ? dados.linhas[0][0] : wxString();
}

void ClassCompra::ConferirSituacao(const wxString& id, const wxString& acao) const
{
    const DataSet dados = database.Execute("SELECT situacao FROM compra WHERE id = " + database.Escapar(id));
    const wxString situacao = dados.linhas.empty() ? wxString("D") : dados.linhas[0][0];
    if (situacao == "E" && acao == "efetivada") {
        throw ERPException(L"Esta compra já foi efetivada.");
    }
    if (situacao == "F" && acao == "efetivada") {
        return;
    }
    if (situacao == "C" || situacao == "F") {
        throw ERPException(wxString::Format(acao == "efetivada" ? L"Esta compra está %s, e não pode ser %s. Conclua a contagem, ou volte a compra para digitação no botão Conferência." :
            L"Esta compra está %s, e não pode ser %s. Volte antes para digitação, no botão Conferência.",
            situacao == "C" ? wxString(L"em conferência") : wxString("conferida"), acao));
    }
    if (situacao != "D") {
        throw ERPException(wxString::Format(L"Esta compra está efetivada, e não pode ser %s.", acao));
    }
}

void ClassCompra::ConferirAberta(const wxString& id) const
{
    if (!database.Execute("SELECT 1 FROM compra WHERE (ts_efetivacao IS NOT NULL OR ts_liberacao IS NOT NULL) AND id = " + database.Escapar(id)).linhas.empty()) {
        throw ERPException(L"Esta compra foi efetivada, ou liberada para conferência, enquanto a tela estava aberta. Cancele e abra de novo.");
    }
}

void ClassCompra::ConferirNota(const Json& compra) const
{
    const wxString modelo = Texto(compra, "/modelo"), texto_chave = Texto(compra, "/chave"), serie = Texto(compra, "/serie"), numero = Texto(compra, "/numero");
    if (modelo == "00") {
        return;
    }
    if (!texto_chave.empty()) {
        const std::optional<Chave> chave = LerChave(texto_chave);
        if (!chave) {
            throw CampoException(L"A chave de acesso não está certa. Confira os 44 caracteres.", "/chave");
        }
        if (chave->modelo != modelo) {
            throw CampoException(wxString::Format(L"A chave de acesso é de uma nota do modelo %s, e o documento escolhido é o %s.", chave->modelo, modelo), "/modelo");
        }
        if (chave->serie != serie || chave->numero != numero) {
            throw CampoException(wxString::Format(L"A chave de acesso é da nota %s, série %s. Acerte o número, a série ou a chave.", chave->numero, chave->serie),
                chave->numero != numero ? "/numero" : "/serie");
        }
    }
    if (Decimal::DoJson(compra.at("numero")).Sinal() <= 0) {
        throw CampoException(L"Preencha o número da nota. Se a compra não tem nota, escolha Sem nota no campo Documento.", "/numero");
    }
}

// Pela chave ou, se uma das duas nao a tem, pelo fornecedor, modelo, serie e numero.
void ClassCompra::ConferirRepetida(const Json& compra, bool restaurando) const
{
    const wxString modelo = Texto(compra, "/modelo"), chave = Texto(compra, "/chave"), id = Texto(compra, "/id");
    if (modelo == "00" || modelo.empty()) {
        return;
    }
    const wxString numero = Texto(compra, "/numero");
    wxString igual = "(c.id_fornecedor = " + database.Escapar(Texto(compra, "/fornecedor/id")) + " AND c.modelo = " + database.Escapar(modelo) +
        " AND COALESCE(c.serie, '') = " + database.Escapar(Texto(compra, "/serie")) + " AND c.numero = " + database.Escapar(numero);
    igual += chave.empty() ? wxString(")") : " AND COALESCE(c.chave, '') = '') OR c.chave = " + database.Escapar(chave);
    const DataSet dados = database.Execute("SELECT c.id, c.data_entrada, c.u_delete, c.ts_delete, p.nome FROM compra c JOIN pessoa p ON p.id = c.id_fornecedor WHERE (" +
        igual + ")" + (restaurando ? " AND c.u_delete IS NULL" : "") + (id.empty() ? wxString() : " AND c.id <> " + database.Escapar(id)) + " ORDER BY c.u_delete IS NOT NULL, c.id DESC LIMIT 1");
    if (dados.linhas.empty()) {
        return;
    }
    const std::vector<wxString>& outra = dados.linhas[0];
    const std::string campo = chave.empty() ? "/numero" : "/chave";
    if (outra[2].empty()) {
        throw CampoException(wxString::Format(L"A nota %s, de \"%s\", já está na compra %s, com entrada em %s.", numero, outra[4], outra[0],
            DataNaTela(Json(outra[1].Left(10).utf8_string()))), campo);
    }
    throw ExcluidoException(wxString::Format(L"A nota %s, de \"%s\", estava na compra %s, que foi excluída por %s em %s.", numero, outra[4], outra[0],
        ClassUsuario(database).Nome(outra[2]), DataNaTela(Json(outra[3].Left(10).utf8_string()))), campo, outra[0]);
}

void ClassCompra::ConferirLocal(const Json& local, const wxString& empresa, const wxString& onde, const std::string& campo) const
{
    const wxString id = Texto(local, "/id");
    if (id.empty()) {
        return;
    }
    const DataSet dados = database.Execute("SELECT nome, ativo, id_empresa FROM local_estoque WHERE id = " + database.Escapar(id));
    if (!dados.linhas.empty() && dados.linhas[0][1] != "1") {
        throw CampoException(wxString::Format(L"%so local \"%s\" não está ativo.", onde, dados.linhas[0][0]), campo);
    }
    if (!dados.linhas.empty() && dados.linhas[0][2] != empresa) {
        throw CampoException(wxString::Format(L"%so local \"%s\" é de outra empresa.", onde, dados.linhas[0][0]), campo);
    }
}

void ClassCompra::ConferirLotes(const Json& item, const wxString& nome) const
{
    const auto falha = [&](const wxString& mensagem) { return CampoException(nome + mensagem, "/itens"); };
    Decimal soma;
    std::set<wxString> numeros;
    for (const Json& lote : item.at("lotes")) {
        const wxString numero = Texto(lote, "/lote"), fabricacao = Texto(lote, "/fabricacao"), validade = Texto(lote, "/validade");
        if (numero.empty() && validade.empty()) {
            throw falha(L"preencha o número ou a validade em todas as linhas da aba Lotes.");
        }
        if (Numero(lote, "/quantidade").Sinal() <= 0) {
            throw falha(L"a quantidade de cada lote precisa ser maior que zero.");
        }
        if (!fabricacao.empty() && !validade.empty() && validade < fabricacao) { // em ISO, a ordem do texto e a das datas
            throw falha(L"a validade do lote não pode ser antes da fabricação.");
        }
        if (!numeros.insert(numero.empty() ? "validade " + validade : numero.Lower()).second) {
            throw falha(wxString::Format(L"o lote \"%s\" está repetido. Junte as quantidades em uma linha.", numero.empty() ? validade : numero));
        }
        soma += Numero(lote, "/quantidade");
    }
    if (soma > Numero(item, "/quantidade_estoque")) {
        throw falha(wxString::Format(L"a soma dos lotes é %s, e passa da quantidade no estoque, que é %s.", FormatarNumero(soma.Texto(0), 0),
            FormatarNumero(Numero(item, "/quantidade_estoque").Texto(0), 0)));
    }
}

void ClassCompra::ConferirItem(const Json& item, const wxString& nome, const wxString& empresa) const
{
    const auto falha = [&](const wxString& mensagem) { return CampoException(nome + mensagem, "/itens"); };
    const wxString produto = Texto(item, "/produto/id");
    if (!produto.empty()) {
        const DataSet dados = database.Execute("SELECT tipo, u_delete, nome FROM produto WHERE id = " + database.Escapar(produto));
        if (dados.linhas.empty() || !dados.linhas[0][1].empty()) {
            throw falha(L"o produto foi excluído. Escolha outro, ou restaure antes.");
        }
        if (dados.linhas[0][0] == "K" || dados.linhas[0][0] == "C") {
            throw falha(wxString::Format(L"\"%s\" é um kit ou um composto, que não tem estoque próprio. Escolha o produto que foi comprado.", dados.linhas[0][2]));
        }
    }
    if (Numero(item, "/quantidade").Sinal() <= 0) {
        throw falha(L"a quantidade precisa ser maior que zero.");
    }
    if (Numero(item, "/fator").Sinal() <= 0) {
        throw falha(L"o fator precisa ser maior que zero.");
    }
    if (Texto(item, "/valor_total").empty()) {
        throw falha(L"preencha o valor unitário ou o valor total.");
    }
    std::vector<std::pair<Caminho, const wchar_t*>> positivos = { { Caminho("/valor_unitario"), L"o valor unitário" }, { Caminho("/valor_total"), L"o valor total" },
        { Caminho("/custo_unitario"), L"o custo unitário" } };
    for (const auto& imposto : item.at("impostos").items()) {
        positivos.push_back({ Caminho("/impostos/" + imposto.key()), L"um valor da aba Impostos" });
    }
    for (const Valor& valor : Valores()) {
        positivos.push_back({ valor.no_item, L"o desconto, o frete, o seguro ou outra despesa" });
    }
    for (const auto& campo : positivos) {
        if (campo.first != Caminho("/impostos/cst_icms") && Numero(item, campo.first).Sinal() < 0) {
            throw falha(wxString(campo.second) + L" não pode ser menor que zero.");
        }
    }
    if (Numero(item, "/desconto") > Numero(item, "/valor_total")) {
        throw falha(L"o desconto é maior que o valor.");
    }
    ConferirLocal(item.at("local"), empresa, nome, "/itens");
    ConferirLotes(item, nome);
}

static wxString NomeDoItem(const Json& item, size_t indice)
{
    return wxString::Format(L"Item %zu, \"%s\": ", indice + 1, Texto(item, "/descricao"));
}

static wxString ChaveDaLigacao(const Json& item)
{
    return Texto(item, "/codigo_fornecedor").Lower() + "\n" + Texto(item, "/unidade").Lower();
}

void ClassCompra::Conferir(const Json& compra) const
{
    ConferirNota(compra);
    const wxString emissao = Texto(compra, "/data_emissao"), entrada = Texto(compra, "/data_entrada"), empresa = Texto(compra, "/empresa/id");
    if (entrada > wxString(wxDateTime::Today().FormatISODate())) {
        throw CampoException(L"A entrada não pode ser depois de hoje.", "/data_entrada");
    }
    if (!emissao.empty() && !entrada.empty() && entrada < emissao) {
        throw CampoException(L"A entrada não pode ser antes da emissão da nota.", "/data_entrada");
    }
    ConferirLocal(compra.at("local"), empresa, L"Cabeçalho: ", "/local");

    const Json& itens = compra.at("itens");
    std::map<wxString, std::pair<wxString, size_t>> ligacoes; // o produto de cada codigo do fornecedor
    for (size_t i = 0; i < itens.size(); i++) {
        const wxString nome = NomeDoItem(itens[i], i), produto = Texto(itens[i], "/produto/id");
        ConferirItem(itens[i], nome, empresa);
        if (Texto(itens[i], "/codigo_fornecedor").empty() || produto.empty()) {
            continue;
        }
        const auto outro = ligacoes.insert({ ChaveDaLigacao(itens[i]), { produto, i } });
        if (outro.first->second.first != produto) {
            throw CampoException(nome + wxString::Format(L"o código do fornecedor e a unidade são os mesmos do item %zu, que é de outro produto.",
                outro.first->second.second + 1), "/itens");
        }
    }
    for (const Valor& valor : Valores()) {
        if (Decimal::DoJson(compra.at("valores").at(valor.na_nota)).Sinal() < 0) {
            throw CampoException(L"O valor não pode ser menor que zero.", "/valores/" + valor.na_nota);
        }
    }
    if (Decimal::DoJson(compra.at("valores").at("frete_a_parte")).Sinal() < 0) {
        throw CampoException(L"O frete não pode ser menor que zero.", "/valores/frete_a_parte");
    }

    const Json& financeiro = compra.at("financeiro");
    if (financeiro.at("gera_financeiro") != true && !financeiro.at("parcelas").empty()) {
        throw CampoException(L"A compra não gera contas a pagar, mas tem parcelas. Exclua as parcelas, ou marque Gera contas a pagar.", "/financeiro/gera_financeiro");
    }
    for (const Json& parcela : financeiro.at("parcelas")) {
        if (Texto(parcela, "/data_vencimento").empty()) {
            throw CampoException(L"Preencha o vencimento de todas as parcelas.", "/financeiro/parcelas");
        }
        if (!Texto(parcela, "/valor").empty() && Numero(parcela, "/valor").Sinal() <= 0) {
            throw CampoException(L"O valor de cada parcela precisa ser maior que zero.", "/financeiro/parcelas");
        }
        if (!emissao.empty() && !Texto(parcela, "/data_vencimento").empty() && Texto(parcela, "/data_vencimento") < emissao) {
            throw CampoException(L"O vencimento de uma parcela não pode ser antes da emissão da nota.", "/financeiro/parcelas");
        }
    }
    const wxString condicao = Texto(financeiro, "/condicao_pagamento/id");
    if (!condicao.empty() && ClassParcelas::Ler(database, condicao).tipo == "V") {
        throw CampoException(L"Esta condição de pagamento é só de venda. Escolha outra.", "/financeiro/condicao_pagamento");
    }
    ClassFinanceiro(database).ConferirPlano(Texto(financeiro, "/plano_contas/id"), "/financeiro/plano_contas");
    ConferirRepetida(compra);
}

ClassCompra::Controle ClassCompra::ControleDoProduto(const wxString& produto) const
{
    const DataSet dados = database.Execute("SELECT nao_controla_estoque, controle_lote FROM produto WHERE id = " + database.Escapar(produto));
    return dados.linhas.empty() ? Controle{ true, "N" } : Controle{ dados.linhas[0][0] != "1", dados.linhas[0][1] };
}

void ClassCompra::PendenciasDosLotes(const Json& compra, std::vector<wxString>& pendencias) const
{
    const Json& itens = compra.at("itens");
    std::map<wxString, std::pair<wxString, size_t>> validades; // de cada lote de um produto
    for (size_t i = 0; i < itens.size(); i++) {
        const Json& item = itens[i];
        const Json& lotes = item.at("lotes");
        const wxString produto = Texto(item, "/produto/id"), controle = ControleDoProduto(produto).lote;
        if (produto.empty() || controle == "N" || Numero(item, "/quantidade_estoque").Sinal() <= 0) {
            continue;
        }
        Decimal soma;
        bool incompleto = false;
        for (const Json& lote : lotes) {
            const wxString numero = Texto(lote, "/lote"), validade = Texto(lote, "/validade");
            soma += Numero(lote, "/quantidade");
            incompleto = incompleto || (controle == "V" ? validade : numero).empty();
            const auto outro = validades.insert({ produto + "\n" + numero.Lower(), { validade, i } });
            if (!numero.empty() && outro.first->second.first != validade) {
                pendencias.push_back(NomeDoItem(item, i) + wxString::Format(L"o lote \"%s\" está com outra validade no item %zu.", numero, outro.first->second.second + 1));
            }
        }
        if (lotes.empty() || soma != Numero(item, "/quantidade_estoque")) {
            const wxString observacao = Texto(item, "/info_adicional"); // ha fornecedor que so escreve o lote nela
            pendencias.push_back(NomeDoItem(item, i) + (!lotes.empty() ? wxString(L"a soma dos lotes é menor que a quantidade no estoque.") :
                L"faltam os lotes, que este produto controla." + (observacao.empty() ? wxString() : wxString::Format(L" A nota diz: \"%s\".", observacao))));
        }
        else if (incompleto) {
            pendencias.push_back(NomeDoItem(item, i) + (controle == "V" ? L"falta a validade de um lote." : L"falta o número de um lote."));
        }
    }
}

std::vector<wxString> ClassCompra::Pendencias(const Json& compra, const Json* entrada) const
{
    std::vector<wxString> pendencias;
    const Json& itens = compra.at("itens");
    const Json& financeiro = compra.at("financeiro");
    size_t sem_produto = 0, sem_local = 0;
    for (size_t i = 0; i < itens.size(); i++) {
        const wxString produto = Texto(itens[i], "/produto/id");
        if (produto.empty()) {
            sem_produto++;
            continue;
        }
        if (Numero(itens[i], "/quantidade_estoque").Sinal() <= 0) {
            pendencias.push_back(NomeDoItem(itens[i], i) + L"a quantidade no estoque é zero. Confira a quantidade e o fator.");
        }
        sem_local += Texto(itens[i], "/local/id").empty() && Texto(compra, "/local/id").empty() && ControleDoProduto(produto).estoque;
    }
    if (itens.empty()) {
        pendencias.push_back(L"Faltam os itens.");
    }
    if (sem_produto > 0) {
        pendencias.push_back(sem_produto == 1 ? wxString(L"Falta escolher o produto de 1 item.") : wxString::Format(L"Falta escolher o produto de %zu itens.", sem_produto));
    }
    if (sem_local > 0) {
        pendencias.push_back(L"Falta o local de estoque.");
    }
    PendenciasDosLotes(entrada ? *entrada : compra, pendencias);

    Decimal parcelas;
    for (const Json& parcela : financeiro.at("parcelas")) {
        parcelas += Numero(parcela, "/valor");
    }
    const Decimal total = Numero(compra, "/valores/v_total");
    if (financeiro.at("gera_financeiro") == true && parcelas != total) {
        pendencias.push_back(financeiro.at("parcelas").empty() ? wxString(L"Faltam as parcelas do contas a pagar.") :
            wxString::Format(L"As parcelas somam %s, e o total da nota é %s.", FormatarNumero(parcelas.Texto(2), 2), FormatarNumero(total.Texto(2), 2)));
    }
    return pendencias;
}

std::vector<wxString> ClassCompra::Avisos(const Json& compra) const
{
    std::vector<wxString> avisos;
    const Json& itens = compra.at("itens");
    for (size_t i = 0; i < itens.size(); i++) {
        const wxString produto = Texto(itens[i], "/produto/id");
        if (!produto.empty() && !itens[i].at("lotes").empty() && ControleDoProduto(produto).lote == "N") {
            avisos.push_back(NomeDoItem(itens[i], i) + L"o produto está sem controle de lote, e os lotes ficam guardados só nesta compra.");
        }
    }
    if (const std::optional<Chave> chave = LerChave(Texto(compra, "/chave"))) {
        const DataSet dados = database.Execute("SELECT cpf_cnpj FROM pessoa WHERE id = " + database.Escapar(Texto(compra, "/fornecedor/id")));
        if (!dados.linhas.empty() && !dados.linhas[0][0].empty() && dados.linhas[0][0] != chave->documento) {
            avisos.push_back(L"O CNPJ que está na chave de acesso não é o do fornecedor. Confira se é a nota certa.");
        }
    }
    return avisos;
}

// ---- Produtos do fornecedor

static ClassCompra::Ligacao ParaLigacao(const std::vector<wxString>& linha)
{
    return { linha[0], linha[1], linha[2], linha[3], linha[4] };
}

static const wxString CAMPOS_LIGACAO = "SELECT l.id_produto, l.codigo, l.unidade, l.descricao, l.fator FROM fornecedor_produto l JOIN produto p ON p.id = l.id_produto "
    "WHERE l.u_delete IS NULL AND p.u_delete IS NULL AND l.id_fornecedor = ";

std::optional<ClassCompra::Ligacao> ClassCompra::DoCodigo(const wxString& fornecedor, const wxString& codigo, const wxString& unidade) const
{
    if (fornecedor.empty() || codigo.empty()) {
        return std::nullopt;
    }
    const DataSet dados = database.Execute(CAMPOS_LIGACAO + database.Escapar(fornecedor) + " AND " + database.SqlMinusculas("l.codigo") + " = " +
        database.SqlMinusculas(database.Escapar(codigo)) + (unidade.empty() ? wxString() : " AND " + database.SqlMinusculas("COALESCE(l.unidade, '')") + " = " +
            database.SqlMinusculas(database.Escapar(unidade))) + " ORDER BY l.id LIMIT 2");
    return dados.linhas.size() == 1 ? std::optional<Ligacao>(ParaLigacao(dados.linhas[0])) : std::nullopt;
}

std::optional<ClassCompra::Ligacao> ClassCompra::DoProduto(const wxString& fornecedor, const wxString& produto) const
{
    if (fornecedor.empty() || produto.empty()) {
        return std::nullopt;
    }
    const DataSet dados = database.Execute(CAMPOS_LIGACAO + database.Escapar(fornecedor) + " AND l.id_produto = " + database.Escapar(produto) + " ORDER BY l.id LIMIT 2");
    return dados.linhas.size() == 1 ? std::optional<Ligacao>(ParaLigacao(dados.linhas[0])) : std::nullopt;
}

std::optional<ClassCompra::Ligacao> ClassCompra::DoGTIN(const wxString& gtin) const
{
    if (gtin.empty()) {
        return std::nullopt;
    }
    const wxString valor = database.Escapar(gtin);
    const DataSet dados = database.Execute("SELECT p.id, '', u.sigla, '', '1' FROM produto p JOIN unidade u ON u.id = p.id_unidade WHERE p.u_delete IS NULL AND (p.gtin = " + valor +
        " OR p.codigo_barras = " + valor + ") UNION ALL SELECT p.id, '', u.sigla, '', e.fator FROM produto_embalagem e JOIN produto p ON p.id = e.id_produto "
        "JOIN unidade u ON u.id = e.id_unidade WHERE e.u_delete IS NULL AND p.u_delete IS NULL AND (e.gtin = " + valor + " OR e.codigo_barras = " + valor + ") LIMIT 2");
    return dados.linhas.size() == 1 ? std::optional<Ligacao>(ParaLigacao(dados.linhas[0])) : std::nullopt;
}

std::optional<ClassCompra::Produto> ClassCompra::DadosDoProduto(const wxString& produto) const
{
    if (produto.empty()) {
        return std::nullopt;
    }
    const DataSet dados = database.Execute("SELECT p.nome, u.sigla, p.gtin, n.codigo FROM produto p LEFT JOIN unidade u ON u.id = p.id_unidade "
        "LEFT JOIN familia_tributaria f ON f.id = p.id_familia_tributaria LEFT JOIN ncm n ON n.id = f.id_ncm WHERE p.id = " + database.Escapar(produto));
    return dados.linhas.empty() ? std::nullopt :
        std::optional<Produto>({ dados.linhas[0][0], dados.linhas[0][1], dados.linhas[0][2], dados.linhas[0][3] });
}

wxString ClassCompra::FatorDaUnidade(const wxString& produto, const wxString& unidade) const
{
    if (produto.empty() || unidade.empty()) {
        return wxString();
    }
    const wxString id = database.Escapar(produto), sigla = database.SqlMinusculas("u.sigla") + " = " + database.SqlMinusculas(database.Escapar(unidade));
    const DataSet dados = database.Execute("SELECT '1' FROM produto p JOIN unidade u ON u.id = p.id_unidade WHERE p.id = " + id + " AND " + sigla +
        " UNION ALL SELECT e.fator FROM produto_embalagem e JOIN unidade u ON u.id = e.id_unidade WHERE e.u_delete IS NULL AND e.id_produto = " + id + " AND " + sigla);
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

wxString ClassCompra::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

void ClassCompra::GravarLigacoes(const Json& compra)
{
    const wxString fornecedor = database.Escapar(Texto(compra, "/fornecedor/id"));
    for (const Json& item : compra.at("itens")) {
        const wxString codigo = Texto(item, "/codigo_fornecedor"), unidade = Texto(item, "/unidade"), produto = Texto(item, "/produto/id"),
            descricao = Texto(item, "/descricao"), fator = Numero(item, "/fator").Texto(0);
        if (codigo.empty() || produto.empty()) {
            continue;
        }
        // Uma que foi excluida volta: e o mesmo codigo.
        const DataSet dados = database.Execute("SELECT id, id_produto, descricao, fator, u_delete FROM fornecedor_produto WHERE id_fornecedor = " + fornecedor +
            " AND " + database.SqlMinusculas("codigo") + " = " + database.SqlMinusculas(database.Escapar(codigo)) + " AND " +
            database.SqlMinusculas("COALESCE(unidade, '')") + " = " + database.SqlMinusculas(database.Escapar(unidade)) + " ORDER BY u_delete IS NOT NULL, id LIMIT 1");
        if (dados.linhas.empty()) {
            database.Execute("INSERT INTO fornecedor_produto(id_fornecedor, codigo, descricao, unidade, id_produto, fator, u_insert, ts_insert) VALUES(" + fornecedor +
                ", " + database.Escapar(codigo) + ", " + database.Escapar(descricao) + ", " + database.Escapar(unidade) + ", " + database.Escapar(produto) + ", " +
                fator + ", " + SqlUsuario() + ", " + database.SqlAgora() + ")");
            continue;
        }
        const std::vector<wxString>& atual = dados.linhas[0];
        Decimal fator_atual;
        Decimal::Ler(atual[3], fator_atual);
        if (atual[1] == produto && atual[2] == descricao && fator_atual == Numero(item, "/fator") && atual[4].empty()) {
            continue;
        }
        database.Execute("UPDATE fornecedor_produto SET id_produto = " + database.Escapar(produto) + ", descricao = " + database.Escapar(descricao) + ", fator = " +
            fator + ", u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora() + ", u_delete = NULL, ts_delete = NULL WHERE id = " + database.Escapar(atual[0]));
    }
}

wxString ClassCompra::PlanoSugerido(const wxString& fornecedor) const
{
    const wxString livre = " AND EXISTS(SELECT 1 FROM plano_contas p WHERE p.u_delete IS NULL AND p.id = m.id_plano_contas) ORDER BY m.id DESC LIMIT 1";
    if (!fornecedor.empty()) {
        for (const wxString& origem : { wxString("compra m WHERE m.id_fornecedor = "), wxString("movimento_financeiro m WHERE m.tipo = 'P' AND m.id_pessoa = ") }) {
            const DataSet dados = database.Execute("SELECT m.id_plano_contas FROM " + origem + database.Escapar(fornecedor) + " AND m.u_delete IS NULL" + livre);
            if (!dados.linhas.empty()) {
                return dados.linhas[0][0];
            }
        }
    }
    const DataSet padrao = database.Execute("SELECT id FROM plano_contas WHERE u_delete IS NULL AND codigo = '4.2.02.001'");
    return padrao.linhas.empty() ? wxString() : padrao.linhas[0][0];
}

bool ClassCompra::AtualizaCusto(const wxString& empresa) const
{
    const DataSet dados = database.Execute("SELECT compra_atualiza_custo FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    return dados.linhas.empty() || dados.linhas[0][0] == "1";
}

wxString ClassCompra::LocalUnico(const wxString& empresa) const
{
    const DataSet dados = database.Execute("SELECT id FROM local_estoque WHERE u_delete IS NULL AND ativo = 1 AND id_empresa = " + database.Escapar(empresa) + " LIMIT 2");
    return dados.linhas.size() == 1 ? dados.linhas[0][0] : wxString();
}
