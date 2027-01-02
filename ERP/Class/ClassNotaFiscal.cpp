#include "ClassNotaFiscal.h"
#include "ClassComplemento.h"
#include "ClassNotaDevolucao.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>

using Json = ClassNotaFiscal::Json;

// 0 se estiver vazio.
static Decimal Numero(const Json& objeto, const char* campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() ? Decimal::DoJson(*valor) : Decimal();
}

static wxString Texto(const Json& objeto, const char* campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() ? TextoDoJson(*valor).Strip(wxString::both) : wxString();
}

std::string ClassNotaFiscal::Regime(const wxString& empresa) const
{
    const DataSet dados = database.Execute("SELECT crt FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    const wxString crt = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    if (crt.empty()) {
        throw CampoException(L"A empresa está sem o regime tributário, que diz se a nota usa CST ou CSOSN. Preencha na aba Fiscal do cadastro dela.",
            "/empresa");
    }
    return crt == "1" || crt == "4" ? "S" : "N";
}

bool ClassNotaFiscal::PrecoComImpostos(const wxString& empresa) const
{
    const DataSet dados = database.Execute("SELECT preco_com_ibs_cbs FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    return !dados.linhas.empty() && dados.linhas[0][0] == "1";
}

static Json Inteiro(const wxString& texto)
{
    long long numero = 0;
    return texto.ToLongLong(&numero) ? Json(numero) : Json();
}

ClassNotaFiscal::Valores ClassNotaFiscal::DoProduto(const wxString& produto) const
{
    const DataSet dados = database.Execute("SELECT p.nome, u.sigla, p.preco_venda, p.gtin, n.codigo, f.cest, f.info_adicional "
        "FROM produto p LEFT JOIN unidade u ON u.id = p.id_unidade LEFT JOIN familia_tributaria f ON f.id = p.id_familia_tributaria "
        "LEFT JOIN ncm n ON n.id = f.id_ncm WHERE p.id = " + database.Escapar(produto));
    if (dados.linhas.empty()) {
        return {};
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    const auto texto = [&](size_t coluna, size_t maximo) { return Json(linha[coluna].Left(maximo).utf8_string()); };
    Decimal numero;
    const Json preco = Decimal::Ler(linha[2], numero) ? numero.Json() : Json();
    return {
        { Json::json_pointer("/descricao"), texto(0, 120) },
        { Json::json_pointer("/unidade"), texto(1, 6) },
        { Json::json_pointer("/preco_final"), preco }, // sai no calculo, se a empresa nao usar
        { Json::json_pointer("/valor_unitario"), preco },
        { Json::json_pointer("/gtin"), texto(3, 14) },
        { Json::json_pointer("/ncm"), texto(4, 8) },
        { Json::json_pointer("/cest"), texto(5, 7) },
        { Json::json_pointer("/info_adicional"), texto(6, 500) },
    };
}

ClassNotaFiscal::Valores ClassNotaFiscal::DaPessoa(const wxString& pessoa) const
{
    const wxString id = database.Escapar(pessoa);
    // O padrao de cada lista; sem nenhum, a consulta vem vazia.
    const auto padrao = [&](const wxString& campos, const wxString& tabela) {
        const DataSet dados = database.Execute("SELECT " + campos + " FROM " + tabela + " WHERE u_delete IS NULL AND id_pessoa = " + id +
            " ORDER BY padrao DESC, id LIMIT 1");
        return dados.linhas.empty() ? std::vector<wxString>(dados.colunas.size()) : dados.linhas[0];
    };
    const DataSet dados = database.Execute("SELECT nome, cpf_cnpj, indicador_ie, ie FROM pessoa WHERE id = " + id);
    if (dados.linhas.empty()) {
        return {};
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    const std::vector<wxString> endereco = padrao("cep, rua, numero, complemento, bairro, id_municipio", "pessoa_endereco");
    const std::vector<wxString> telefone = padrao("numero", "pessoa_telefone"), email = padrao("email", "pessoa_email");
    const auto campo = [](const char* nome) { return Json::json_pointer(std::string("/destinatario/") + nome); };
    const auto texto = [](const wxString& valor, size_t maximo) { return Json(valor.Left(maximo).utf8_string()); };
    Valores valores = {
        { campo("nome"), texto(linha[0], 60) },
        { campo("cpf_cnpj"), texto(linha[1], 14) },
        { campo("indicador_ie"), linha[2].empty() ? Json() : Json(linha[2].utf8_string()) },
        { campo("ie"), texto(linha[3], 14) },
        { campo("email"), texto(email[0], 60) },
        { campo("telefone"), texto(telefone[0], 14) },
        { campo("cep"), texto(endereco[0], 8) },
        { campo("rua"), texto(endereco[1], 60) },
        { campo("numero"), texto(endereco[2], 60) },
        { campo("complemento"), texto(endereco[3], 60) },
        { campo("bairro"), texto(endereco[4], 60) },
        { campo("municipio"), Inteiro(endereco[5]) },
    };
    const DataSet cliente = database.Execute("SELECT consumidor_final FROM cliente WHERE id_pessoa = " + id + " AND u_delete IS NULL");
    if (!cliente.linhas.empty()) {
        valores.push_back({ Json::json_pointer("/consumidor_final"), cliente.linhas[0][0] == "1" });
    }
    return valores;
}

std::vector<std::pair<wxString, ClassNotaFiscal::Valores>> ClassNotaFiscal::OutrosEnderecos(const wxString& pessoa, const std::string& local) const
{
    const DataSet dados = database.Execute("SELECT e.cep, e.rua, e.numero, e.complemento, e.bairro, e.id_municipio, m.nome, m.uf "
        "FROM pessoa_endereco e LEFT JOIN municipio m ON m.id = e.id_municipio WHERE e.u_delete IS NULL AND e.id_pessoa = " +
        database.Escapar(pessoa) + " ORDER BY e.padrao DESC, e.id");
    std::vector<std::pair<wxString, Valores>> enderecos;
    for (size_t i = 1; i < dados.linhas.size(); i++) { // o primeiro e o do cliente, na mesma ordem de DaPessoa()
        const std::vector<wxString>& linha = dados.linhas[i];
        wxString descricao;
        const auto juntar = [&](const wxString& separador, const wxString& texto) {
            if (!texto.empty()) {
                descricao += (descricao.empty() ? wxString() : separador) + texto;
            }
        };
        juntar(wxString(), linha[1]);
        juntar(", ", linha[2]);
        juntar(", ", linha[3]);
        juntar(", ", linha[4]);
        juntar(", ", linha[6].empty() ? wxString() : linha[6] + "/" + linha[7]);
        const auto texto = [&](size_t coluna, size_t maximo) { return Json(linha[coluna].Left(maximo).utf8_string()); };
        enderecos.push_back({ descricao, {
            { Json::json_pointer("/" + local + "/cep"), texto(0, 8) },
            { Json::json_pointer("/" + local + "/rua"), texto(1, 60) },
            { Json::json_pointer("/" + local + "/numero"), texto(2, 60) },
            { Json::json_pointer("/" + local + "/complemento"), texto(3, 60) },
            { Json::json_pointer("/" + local + "/bairro"), texto(4, 60) },
            { Json::json_pointer("/" + local + "/municipio"), Inteiro(linha[5]) },
        } });
    }
    return enderecos;
}

ClassNotaFiscal::Valores ClassNotaFiscal::SemLocal(const std::string& local)
{
    Valores valores;
    for (const char* campo : { "cpf_cnpj", "nome", "ie", "email", "telefone", "cep", "rua", "numero", "complemento", "bairro" }) {
        valores.push_back({ Json::json_pointer("/" + local + "/" + campo), "" });
    }
    valores.push_back({ Json::json_pointer("/" + local + "/municipio"), Json() });
    valores.push_back({ Json::json_pointer("/" + local + "/outro"), false });
    return valores;
}

Json ClassNotaFiscal::TotalDoItem(const Json& quantidade, const Json& valor_unitario)
{
    Decimal quanto, valor;
    return Decimal::Ler(TextoDoJson(quantidade), quanto) && Decimal::Ler(TextoDoJson(valor_unitario), valor) ?
        (quanto * valor).Arredondar(2).Json() : Json();
}

Json ClassNotaFiscal::LiquidoDoItem(const Json& item)
{
    return Texto(item, "valor_total").empty() ? Json() : (Numero(item, "valor_total") - Numero(item, "desconto") +
        Numero(item, "frete") + Numero(item, "seguro") + Numero(item, "outras")).Arredondar(2).Json();
}

// Cada item fica com a parte dele, conforme o valor total. O que se arredonda em um vai para o
// seguinte, e a soma e sempre igual ao da nota.
static void Dividir(Json& itens, const Json& da_nota, const char* campo)
{
    Decimal total, soma;
    if (!Decimal::Ler(TextoDoJson(da_nota), total)) {
        return; // vazio: vale o de cada item
    }
    for (const Json& item : itens) {
        soma += Numero(item, "valor_total");
    }
    Decimal acumulado, dividido;
    for (size_t i = 0; i < itens.size(); i++) {
        acumulado += Numero(itens[i], "valor_total");
        const bool ultimo = i + 1 == itens.size();
        const Decimal ate_aqui = (ultimo ? total : soma > 0 ? total * acumulado / soma : Decimal()).Arredondar(2);
        const Decimal parte = ate_aqui - dividido;
        itens[i][campo] = parte == 0 ? Json() : parte.Json();
        dividido += parte;
    }
}

// Valor de um imposto na coluna: null se nao houver nenhum dos campos.
static Json Copia(const Json& imposto, std::initializer_list<const char*> campos)
{
    Decimal soma;
    bool tem = false;
    for (const char* campo : campos) {
        tem = tem || !Texto(imposto, campo).empty();
        soma += Numero(imposto, campo);
    }
    return tem ? soma.Json() : Json();
}

// Com o IBS e a CBS dentro do preco, comeca por ele, e o calculo dos impostos os tira.
void ClassNotaFiscal::PorPreco(Json& item) const
{
    if (!Texto(item, "preco_final").empty()) {
        item["valor_unitario"] = item.at("preco_final");
    }
    if (!impostos.PrecoComImpostos()) { // a nota mudou de empresa, ou ela deixou de usar: o preco e o mesmo, sem eles
        item["preco_final"] = nullptr;
    }
    item["preco_com_impostos"] = impostos.PrecoComImpostos() ? "S" : "";
    if (impostos.Complementar() && !Texto(item, "quantidade").empty() && Numero(item, "quantidade") == 0) {
        item["valor_total"] = Numero(item, "valor_total").Arredondar(2).Json();
        return;
    }
    item["valor_total"] = TotalDoItem(item.at("quantidade"), item.at("valor_unitario"));
}

void ClassNotaFiscal::CalcularItem(const Json& nota, Json& item)
{
    impostos.SetNota(nota);
    if (!impostos.Devolucao()) {
        PorPreco(item);
    }
    impostos.Calcular(item);
    item["valor_liquido"] = LiquidoDoItem(item);
}

void ClassNotaFiscal::Calcular(Json& nota)
{
    impostos.SetNota(nota);
    Json& itens = nota.at("itens");
    Json& totais = nota.at("totais");
    if (!impostos.Devolucao()) { // nela, os valores de cada item ja vem prontos
        for (Json& item : itens) {
            PorPreco(item);
        }
        Dividir(itens, totais.at("desconto_nota"), "desconto");
        Dividir(itens, totais.at("outras_nota"), "outras");
        Dividir(itens, nota.at("transporte").at("frete_nota"), "frete");
        Dividir(itens, nota.at("transporte").at("seguro_nota"), "seguro");
    }

    std::map<std::string, Decimal> somas;
    for (const char* total : { "v_produtos", "v_desconto", "v_frete", "v_seguro", "v_outras", "v_bc_icms", "v_icms", "v_icms_deson", "v_fcp",
            "v_icms_dest", "v_bc_st", "v_st", "v_fcp_st", "v_ipi", "v_ipi_devol", "v_pis", "v_cofins", "v_ibs", "v_cbs", "v_is", "v_nota",
            "v_total" }) {
        somas[total] = 0;
    }
    for (Json& item : itens) {
        impostos.Calcular(item);
        item["valor_liquido"] = LiquidoDoItem(item);
        const Json& icms = item.at("icms");
        const Json& ipi = item.at("ipi");
        const Json& reforma = item.at("reforma");
        const wxString cst = Texto(icms, "cst");
        item["cst_icms"] = (cst.empty() ? Texto(icms, "csosn") : cst).utf8_string();
        item["v_bc_icms"] = Copia(icms, { "vBC" });
        item["v_icms"] = Copia(icms, { "vICMS", "vICMSMono" });
        item["v_st"] = Copia(icms, { "vICMSST" });
        item["cst_ipi"] = Texto(ipi, "cst").utf8_string();
        item["v_ipi"] = Copia(ipi, { "vIPI" });
        item["cst_pis"] = Texto(item.at("pis"), "cst").utf8_string();
        item["v_pis"] = Copia(item.at("pis"), { "vPIS" });
        item["cst_cofins"] = Texto(item.at("cofins"), "cst").utf8_string();
        item["v_cofins"] = Copia(item.at("cofins"), { "vCOFINS" });
        item["v_ibs"] = Copia(reforma, { "vIBSUF", "vIBSMun" });
        item["v_cbs"] = Copia(reforma, { "vCBS" });
        item["v_is"] = Copia(reforma, { "vIS" });

        const Decimal produto = item.at("compoe_total") == true ? Numero(item, "valor_total") : Decimal(); // o que nao e cobrado fica de fora
        const Decimal desoneracao = Texto(icms, "indDeduzDeson") == "1" ? Numero(icms, "vICMSDeson") : Decimal();
        somas["v_produtos"] += produto;
        somas["v_desconto"] += Numero(item, "desconto");
        somas["v_frete"] += Numero(item, "frete");
        somas["v_seguro"] += Numero(item, "seguro");
        somas["v_outras"] += Numero(item, "outras");
        somas["v_bc_icms"] += Numero(icms, "vBC");
        somas["v_icms"] += Numero(icms, "vICMS");
        somas["v_icms_deson"] += Numero(icms, "vICMSDeson");
        somas["v_fcp"] += Numero(icms, "vFCP");
        somas["v_icms_dest"] += Numero(icms, "vICMSUFDest");
        somas["v_bc_st"] += Numero(icms, "vBCST");
        somas["v_st"] += Numero(icms, "vICMSST");
        somas["v_fcp_st"] += Numero(icms, "vFCPST");
        somas["v_ipi"] += Numero(ipi, "vIPI");
        somas["v_ipi_devol"] += Numero(ipi, "vIPIDevol");
        for (const char* coluna : { "v_pis", "v_cofins", "v_ibs", "v_cbs", "v_is" }) {
            somas[coluna] += Numero(item, coluna);
        }
        // O vNF: o IBS, a CBS e o Seletivo nao entram nele, e tem um total proprio na nota.
        const Decimal da_nota = produto - Numero(item, "desconto") - desoneracao + Numero(item, "frete") + Numero(item, "seguro") +
            Numero(item, "outras") + Numero(icms, "vICMSST") + Numero(icms, "vFCPST") + Numero(icms, "vICMSMonoReten") +
            Numero(ipi, "vIPI") + Numero(ipi, "vIPIDevol");
        somas["v_nota"] += da_nota;
        somas["v_total"] += da_nota + (impostos.Cobra() ? Numero(reforma, "vIBSUF") + Numero(reforma, "vIBSMun") + Numero(reforma, "vCBS") +
            Numero(reforma, "vIS") : Decimal());
    }
    for (const auto& soma : somas) {
        totais[soma.first] = soma.second.Arredondar(2).Json();
    }
    if (Texto(nota, "modelo") == "65") { // na NFC-e, o troco e exigido, e precisa ser exato
        Decimal pago;
        for (const Json& pagamento : nota.at("pagamentos")) {
            pago += Numero(pagamento, "valor");
        }
        const Decimal troco = pago - Numero(totais, "v_total");
        totais["troco"] = troco > 0 ? troco.Json() : Json();
    }
}

// ---- Conferencias

static void ConferirNaoNegativo(const Json& objeto, const char* campo, const wxString& nome, const std::string& foco)
{
    if (Numero(objeto, campo) < 0) {
        throw CampoException(wxString::Format(L"%s não pode ser menor que zero.", nome), foco);
    }
}

bool ClassNotaFiscal::ChaveValida(const wxString& chave)
{
    return chave.length() == 44 && chave[43] == DigitoDaChave(chave);
}

wxUniChar ClassNotaFiscal::DigitoDaChave(const wxString& chave)
{
    int soma = 0, peso = 2;
    for (size_t i = 43; i-- > 0;) { // o CNPJ, no meio dela, pode ter letras
        const int codigo = static_cast<int>(chave[i].GetValue()) - '0';
        if (!((codigo >= 0 && codigo <= 9) || (codigo >= 17 && codigo <= 42))) {
            return 0;
        }
        soma += codigo * peso;
        peso = peso == 9 ? 2 : peso + 1;
    }
    const int resto = soma % 11;
    return wxUniChar('0' + (resto < 2 ? 0 : 11 - resto));
}

void ClassNotaFiscal::Conferir(const Json& nota) const
{
    const std::string regime = Regime(Texto(nota.at("empresa"), "id"));
    const bool complementar = ClassComplemento::EhComplementar(database, nota);
    int numero = 0;
    for (const Json& item : nota.at("itens")) {
        ConferirItem(item, wxString::Format(L"No item %d (%s)", ++numero, Texto(item, "descricao")), regime, complementar);
    }
    const Json& totais = nota.at("totais");
    const Json& transporte = nota.at("transporte");
    ConferirNaoNegativo(totais, "desconto_nota", L"O desconto da nota", "/totais/desconto_nota");
    ConferirNaoNegativo(totais, "outras_nota", L"O valor das outras despesas", "/totais/outras_nota");
    ConferirNaoNegativo(totais, "troco", L"O troco", "/totais/troco");
    ConferirNaoNegativo(transporte, "frete_nota", L"O frete da nota", "/transporte/frete_nota");
    ConferirNaoNegativo(transporte, "seguro_nota", L"O seguro da nota", "/transporte/seguro_nota");
    for (const Json& pagamento : nota.at("pagamentos")) {
        ConferirNaoNegativo(pagamento, "valor", L"O valor do pagamento", "/pagamentos");
        if (Texto(pagamento, "forma") == "99" && Texto(pagamento, "descricao").empty()) {
            throw CampoException(L"Diga qual é a outra forma de pagamento, no campo \"Qual\".", "/pagamentos");
        }
    }
    for (const Json& volume : transporte.at("volumes")) {
        ConferirNaoNegativo(volume, "quantidade", L"A quantidade de volumes", "/transporte/volumes");
        ConferirNaoNegativo(volume, "peso_liquido", L"O peso líquido", "/transporte/volumes");
        ConferirNaoNegativo(volume, "peso_bruto", L"O peso bruto", "/transporte/volumes");
    }
    for (const Json& referencia : nota.at("referencias")) {
        if (!ChaveValida(Texto(referencia, "chave"))) {
            throw CampoException(wxString::Format(L"A chave de acesso \"%s\", das notas referenciadas, não está certa. Confira os 44 caracteres.",
                Texto(referencia, "chave")), "/referencias");
        }
    }
    // A Sefaz nao aceita as duas formas na mesma nota (rejeicao 1010).
    const Json& itens = nota.at("itens");
    if (!nota.at("referencias").empty() && std::any_of(itens.begin(), itens.end(), [](const Json& item) { return !Texto(item, "ref_chave").empty(); })) {
        throw CampoException(L"A nota de origem está nos itens e também na aba Referências, e a Sefaz aceita só um dos dois. Deixe em um lugar só.",
            "/referencias");
    }
    if (complementar) {
        ClassComplemento(database).Conferir(nota);
    }
    ConferirDevolucao(nota);
    if (!Texto(nota, "id_devolucao").empty()) {
        ClassNotaDevolucao(database).ConferirNota(nota);
    }
    const wxString emissao = Texto(nota, "data_emissao"), saida = Texto(nota, "data_saida");
    if (!saida.empty() && saida < emissao) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"A saída não pode ser antes da emissão.", "/data_saida");
    }
}

// O que a Sefaz exige de uma devolucao, e que da para saber antes.
void ClassNotaFiscal::ConferirDevolucao(const Json& nota) const
{
    if (database.Execute("SELECT 1 FROM natureza_operacao WHERE finalidade = 4 AND id = " +
            database.Escapar(Texto(nota.at("natureza"), "id"))).linhas.empty()) {
        return;
    }
    const Json& referencias = nota.at("referencias");
    if (referencias.size() > 1) { // rejeicao 255
        throw CampoException(L"Na devolução, a aba Referências aceita só uma nota. Para devolver mercadorias de mais de uma, apague as chaves daqui e "
            L"preencha a da nota de origem em cada item.", "/referencias");
    }
    int numero = 0;
    for (const Json& item : nota.at("itens")) {
        numero++;
        const wxString cfop = Texto(item.at("cfop"), "codigo");
        if (cfop != "5921" && cfop != "6921" && referencias.empty() && Texto(item, "ref_chave").empty()) { // rejeicao 321, que dispensa as embalagens
            throw CampoException(wxString::Format(L"Falta a chave da nota de origem no item %d (%s). Na devolução, preencha a chave em todos os itens ou, "
                L"se a nota de origem for uma só, na aba Referências.", numero, Texto(item, "descricao")), "/referencias");
        }
    }
    for (const Json& pagamento : nota.at("pagamentos")) {
        if (Texto(pagamento, "forma") != "90") { // rejeicao 871
            throw CampoException(L"A devolução não tem pagamento na nota, e a Sefaz recusa outra forma. Apague o que está na aba Pagamento, ou escolha "
                L"\"Sem pagamento\".", "/pagamentos");
        }
    }
}

void ClassNotaFiscal::ConferirItem(const Json& item, const wxString& nome, const std::string& regime, bool complementar) const
{
    const auto falha = [&](const wxString& mensagem) { return CampoException(nome + ", " + mensagem, "/itens"); };
    if (Numero(item, "quantidade").Sinal() < (complementar ? 0 : 1)) {
        throw falha(complementar ? L"a quantidade não pode ser menor que zero." : L"a quantidade precisa ser maior que zero.");
    }
    if (Numero(item, "valor_total") < 0) {
        throw falha(L"o valor total não pode ser menor que zero.");
    }
    for (const auto& campo : std::initializer_list<std::pair<const char*, const wchar_t*>>{ { "preco_final", L"o preço com IBS e CBS" },
            { "valor_unitario", L"o valor unitário" }, { "desconto", L"o desconto" }, { "frete", L"o frete" }, { "seguro", L"o seguro" },
            { "outras", L"o valor das outras despesas" } }) {
        if (Numero(item, campo.first) < 0) {
            throw falha(wxString(campo.second) + L" não pode ser menor que zero.");
        }
    }
    if (Numero(item, "desconto") > Numero(item, "valor_total")) {
        throw falha(L"o desconto é maior que o valor.");
    }
    // A empresa pode ter mudado depois de o item ser preenchido.
    const Json& icms = item.at("icms");
    const wxString cst = Texto(icms, "cst"), csosn = Texto(icms, "csosn");
    if (regime == "S" ? !cst.empty() : !csosn.empty()) {
        throw falha(regime == "S" ? wxString::Format(L"o ICMS está com o CST %s, e a empresa usa CSOSN. Abra o item e escolha o CSOSN.", cst) :
            wxString::Format(L"o ICMS está com o CSOSN %s, e a empresa usa CST. Abra o item e escolha o CST.", csosn));
    }

    Decimal nos_lotes;
    for (const Json& lote : item.at("lotes")) {
        const Decimal quantidade = Numero(lote, "quantidade");
        const wxString id = Texto(lote.at("lote"), "id");
        if (id.empty() || quantidade.Sinal() <= 0) {
            throw falha(L"escolha o lote e a quantidade em todas as linhas da aba Lotes.");
        }
        if (database.Execute("SELECT 1 FROM produto_lote WHERE id = " + database.Escapar(id) + " AND id_produto = " +
                database.Escapar(Texto(item.at("produto"), "id"))).linhas.empty()) {
            throw falha(wxString::Format(L"o lote \"%s\" é de outro produto.", Texto(lote.at("lote"), "lote")));
        }
        nos_lotes += quantidade;
    }
    if (nos_lotes > Numero(item, "quantidade")) {
        throw falha(L"a soma dos lotes passa da quantidade.");
    }

    const wxString origem = Texto(item, "ref_chave");
    if (!origem.empty() && !ChaveValida(origem)) {
        throw falha(L"a chave da nota de origem não está certa. Confira os 44 caracteres.");
    }
    if (!Texto(item, "ref_item").empty()) {
        if (origem.empty()) {
            throw falha(L"falta a chave da nota de origem. Só o número do item não basta.");
        }
        if (Numero(item, "ref_item") < 1 || Numero(item, "ref_item") > 990) {
            throw falha(L"o item na nota de origem precisa ser de 1 a 990.");
        }
    }
}

void ClassNotaFiscal::ConferirSituacao(const wxString& id, const wxString& acao) const
{
    const DataSet dados = database.Execute("SELECT situacao FROM nota_fiscal WHERE id = " + database.Escapar(id));
    if (!dados.linhas.empty() && dados.linhas[0][0] == "T") {
        throw ERPException(wxString::Format(L"Esta nota foi emitida em contingência e não pode mais ser %s. O que falta é transmitir para a Sefaz.", acao));
    }
    if (!dados.linhas.empty() && dados.linhas[0][0] != "R" && dados.linhas[0][0] != "J") {
        throw ERPException(wxString::Format(L"Esta nota já foi enviada e não pode mais ser %s. Só um rascunho ou uma nota rejeitada pode.", acao));
    }
}

void ClassNotaFiscal::ConferirExclusao(const wxString& id) const
{
    ConferirSituacao(id, L"excluída");
    if (!database.Execute("SELECT 1 FROM nota_fiscal WHERE forma_emissao = 9 AND id = " + database.Escapar(id)).linhas.empty()) {
        throw ERPException(L"Esta nota foi entregue ao cliente em contingência, e a Sefaz precisa receber. Acerte o que ela recusou e emita de novo.");
    }
}

// Numero, empresa e modelo das notas em que ele e o ultimo da empresa ("=") ou nao e ("<>").
static wxString SqlUltimoNumero(const wxString& id, const wxString& comparacao)
{
    return "SELECT n.numero, e.id_pessoa, n.modelo FROM nota_fiscal n JOIN empresa e ON e.id_pessoa = n.id_empresa WHERE n.id = " + id +
        " AND n.situacao IN ('R', 'J') AND n.numero IS NOT NULL AND (n.serie = CASE WHEN n.modelo = 65 THEN e.serie_nfce ELSE e.serie_nfe END "
        "AND COALESCE(SUBSTR(n.chave, 21, 2), n.modelo) = n.modelo " // o modelo pode ter mudado depois do numero
        "AND n.numero = CASE WHEN n.modelo = 65 THEN e.numero_ult_nfce ELSE e.numero_ult_nfe END "
        "AND n.ambiente = CASE WHEN e.homologacao = 1 THEN 2 ELSE 1 END) " + comparacao + " 1";
}

wxString ClassNotaFiscal::NumeroSemUso(const wxString& id) const
{
    const DataSet dados = database.Execute(SqlUltimoNumero(database.Escapar(id), "<>"));
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

void ClassNotaFiscal::SoltarAnterior(const wxString& id) const
{
    database.Execute("UPDATE nota_fiscal SET id_substituta = NULL WHERE id_substituta = " + database.Escapar(id));
}

void ClassNotaFiscal::DevolverNumero(const wxString& id) const
{
    const DataSet dados = database.Execute(SqlUltimoNumero(database.Escapar(id), "="));
    if (dados.linhas.empty()) {
        return;
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    const wxString numero = linha[2] == "65" ? "numero_ult_nfce" : "numero_ult_nfe";
    database.Execute("UPDATE nota_fiscal SET numero = NULL, chave = NULL WHERE id = " + database.Escapar(id));
    database.Execute("UPDATE empresa SET " + numero + " = " + numero + " - 1 WHERE id_pessoa = " + linha[1] + " AND " + numero + " = " + linha[0]);
}
