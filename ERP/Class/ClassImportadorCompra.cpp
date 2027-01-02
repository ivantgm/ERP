#include "ClassImportadorCompra.h"
#include "ClassManifesto.h"
#include "ClassEstoque.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>
#include <functional>
#include <map>

using Json = ClassImportadorCompra::Json;
using Caminho = Json::json_pointer;
using LeitorNFe::Grupo;

static const Caminho ITENS("/itens");
static const Caminho PARCELAS("/financeiro/parcelas");
static const int CASAS_FATOR = 6;
static const int CASAS_ESTOQUE = 3;

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Json ParaJson(const wxString& texto)
{
    return texto.empty() ? Json() : Json(texto.utf8_string());
}

static Json OuVazio(const Decimal& valor)
{
    return valor.Sinal() == 0 ? Json() : valor.Json();
}

// O codigo de barras, que a nota preenche com SEM GTIN quando nao tem.
static wxString GTIN(const Grupo& prod, const char* campo)
{
    const wxString gtin = prod.Texto(campo);
    return SoNumeros(gtin) ? gtin : wxString();
}

ClassImportadorCompra::ClassImportadorCompra(ClassDatabase& database, const std::string& xml)
    : database(database), regras(database), xml(xml), nota(xml)
{
    bate = SomaDosItens() == nota.Total();
    if (!bate) { // ha quem desconte o ICMS desonerado sem preencher o indicador
        deson_no_total = true;
        bate = SomaDosItens() == nota.Total();
        deson_no_total = bate;
    }
}

std::unique_ptr<ClassImportadorCompra> ClassImportadorCompra::DaCompra(ClassDatabase& database, const wxString& compra)
{
    const DataSet dados = database.Execute("SELECT HEX(xml) FROM compra WHERE xml IS NOT NULL AND id = " + database.Escapar(compra));
    return dados.linhas.empty() || dados.linhas[0][0].empty() ? nullptr :
        std::make_unique<ClassImportadorCompra>(database, DeHexadecimal(dados.linhas[0][0]));
}

void ClassImportadorCompra::GravarXML(const wxString& compra) const
{
    database.Execute("UPDATE compra SET xml = X'" + ParaHexadecimal(xml) + "' WHERE id = " + database.Escapar(compra));
}

wxString ClassImportadorCompra::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

// ---- O que pode entrar

wxString ClassImportadorCompra::Documento(const Grupo& pessoa) const
{
    return (pessoa.Tem("CNPJ") ? pessoa.Texto("CNPJ") : pessoa.Texto("CPF")).Upper();
}

wxString ClassImportadorCompra::Nome(void) const
{
    return wxString::Format(L"nota %s, de \"%s\"", nota.ide.Texto("nNF"), nota.emit.Texto("xNome"));
}

wxString ClassImportadorCompra::Empresa(void) const
{
    const wxString documento = Documento(nota.dest);
    const DataSet dados = documento.empty() ? DataSet() : database.Execute("SELECT e.id_pessoa FROM empresa e JOIN pessoa p ON p.id = e.id_pessoa "
        "WHERE e.u_delete IS NULL AND p.cpf_cnpj = " + database.Escapar(documento) + " ORDER BY e.id_pessoa LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

void ClassImportadorCompra::ConferirNota(void) const
{
    const wxString situacao = nota.protocolo.Texto("cStat"), finalidade = nota.ide.Texto("finNFe");
    if (!nota.protocolo.Existe()) {
        throw ERPException(L"O arquivo tem só a nota, sem a autorização da Sefaz. Peça ao fornecedor o XML da nota autorizada.");
    }
    if ((situacao != "100" && situacao != "150") || nota.protocolo.Texto("chNFe") != nota.chave) {
        throw ERPException(wxString::Format(L"A %s, não está autorizada pela Sefaz: %s", Nome(), nota.protocolo.Texto("xMotivo")));
    }
    const wxString empresa = Empresa();
    if (empresa.empty()) {
        throw ERPException(wxString::Format(L"A %s, não é para nenhuma das suas empresas. Ela é para \"%s\", %s.", Nome(), nota.dest.Texto("xNome"),
            LeitorNFe::DocumentoDe(nota.dest)));
    }
    if (finalidade == "4") {
        throw ERPException(wxString::Format(L"A %s, é uma devolução. A devolução de cliente vai entrar pelo módulo de vendas.", Nome()));
    }
    if (finalidade != "1") {
        throw ERPException(wxString::Format(L"A %s, é complementar, de ajuste ou de crédito e débito, e não traz mercadoria. Ela não entra como compra.", Nome()));
    }
    if (nota.ide.Texto("tpNF") == "0") {
        throw ERPException(wxString::Format(L"A %s, é de entrada na empresa que a emitiu. A mercadoria foi para lá, e não entra como compra.", Nome()));
    }
    const DataSet manifesto = database.Execute("SELECT situacao FROM manifesto WHERE u_delete IS NULL AND situacao <> 'A' AND chave = " +
        database.Escapar(nota.chave) + " LIMIT 1");
    if (!manifesto.linhas.empty()) {
        throw ERPException(wxString::Format(manifesto.linhas[0][0] == "C" ? L"A %s, foi cancelada pelo fornecedor." : L"A %s, foi denegada pela Sefaz.", Nome()));
    }
}

void ClassImportadorCompra::Conferir(void) const
{
    ConferirNota();
    regras.ConferirRepetida(Json{ { "id", nullptr }, { "modelo", nota.ide.Texto("mod").utf8_string() }, { "serie", nota.ide.Texto("serie").utf8_string() },
        { "numero", nota.ide.Texto("nNF").utf8_string() }, { "chave", nota.chave.utf8_string() }, { "fornecedor", { { "id", ParaJson(Fornecedor()) } } } });
}

// ---- Fornecedor

wxString ClassImportadorCompra::Fornecedor(void) const
{
    return regras.FornecedorDoDocumento(Documento(nota.emit));
}

bool ClassImportadorCompra::EhDoFornecedor(const wxString& fornecedor) const
{
    return !database.Execute("SELECT 1 FROM pessoa WHERE id = " + database.Escapar(fornecedor) + " AND cpf_cnpj = " +
        database.Escapar(Documento(nota.emit))).linhas.empty();
}

void ClassImportadorCompra::PreencherFornecedor(Json& registro) const
{
    const ClassCadastro cadastro("fornecedor", database);
    const DataSet pessoa = database.Execute("SELECT id FROM pessoa WHERE cpf_cnpj = " + database.Escapar(Documento(nota.emit)) + " ORDER BY u_delete IS NOT NULL, id LIMIT 1");
    if (!pessoa.linhas.empty()) {
        registro = cadastro.LerOrigem(pessoa.linhas[0][0]);
        return;
    }
    const wxString ie = nota.emit.Texto("IE");
    registro["nome"] = nota.emit.Texto("xNome").Left(100).utf8_string();
    registro["fantasia"] = ParaJson(nota.emit.Texto("xFant").Left(100));
    registro["cpf_cnpj"] = Documento(nota.emit).utf8_string();
    registro["ie"] = SoNumeros(ie) ? ParaJson(ie) : Json();
    registro["indicador_ie"] = SoNumeros(ie) && !ie.empty() ? "1" : ie.Upper() == "ISENTO" ? "2" : "9";

    const Grupo de = nota.emit.Abrir("enderEmit");
    if (!de.Existe()) {
        return;
    }
    Json endereco = cadastro.NovoItem(Caminho("/enderecos"));
    for (const auto& campo : { std::pair<const char*, const char*>("cep", "CEP"), { "rua", "xLgr" }, { "numero", "nro" }, { "complemento", "xCpl" }, { "bairro", "xBairro" } }) {
        endereco[campo.first] = ParaJson(de.Texto(campo.second).Left(campo.first == std::string("numero") ? 20 : 100));
    }
    const DataSet municipio = database.Execute("SELECT id FROM municipio WHERE u_delete IS NULL AND cod_ibge = " + database.Escapar(de.Texto("cMun")) + " LIMIT 1");
    if (!municipio.linhas.empty()) {
        endereco["municipio"] = cadastro.LerLookup(cadastro.Estrutura().at("campos").at("enderecos").at("campos").at("municipio"), municipio.linhas[0][0]);
    }
    endereco["padrao"] = true;
    registro["enderecos"].push_back(endereco);
    if (de.Tem("fone")) {
        Json telefone = cadastro.NovoItem(Caminho("/telefones"));
        telefone["numero"] = de.Texto("fone").utf8_string();
        telefone["padrao"] = true;
        registro["telefones"].push_back(telefone);
    }
}

// ---- Valores de cada item

static Decimal ForaDoItem(const Grupo& det) // o que soma ao total e nao tem campo proprio na compra
{
    Decimal soma = det.Numero("imposto/ICMS/*/vICMSMonoReten") + det.Numero("imposto/II/vII") + det.Numero("impostoDevol/IPI/vIPIDevol");
    for (const wxString& nome : { wxString("PIS"), wxString("COFINS") }) {
        const Grupo grupo = det.Abrir("imposto/" + nome + "ST");
        soma += grupo.Texto("indSoma" + nome + "ST") == "1" ? grupo.Numero("v" + nome) : Decimal();
    }
    return soma;
}

void ClassImportadorCompra::LerValores(const Grupo& det, Json& item) const
{
    const Grupo prod = det.Abrir("prod"), imposto = det.Abrir("imposto"), icms = imposto.Abrir("ICMS/*"), reforma = imposto.Abrir("IBSCBS");
    const bool cobrado = prod.Texto("indTot") != "0";
    item["valor_unitario"] = cobrado ? prod.Numero("vUnCom").Json() : Json(0);
    item["valor_total"] = cobrado ? prod.Numero("vProd").Json() : Json(0);
    const bool deduz = deson_no_total || icms.Texto("indDeduzDeson") == "1";
    item["desconto"] = OuVazio(prod.Numero("vDesc") + (deduz ? icms.Numero("vICMSDeson") : Decimal()));
    item["frete"] = OuVazio(prod.Numero("vFrete"));
    item["seguro"] = OuVazio(prod.Numero("vSeg"));
    item["outras"] = OuVazio(prod.Numero("vOutro") + ForaDoItem(det));

    Json& impostos = item.at("impostos");
    impostos["cst_icms"] = ParaJson(icms.Tem("CST") ? icms.Texto("CST") : icms.Texto("CSOSN"));
    const bool simples = icms.Tem("vCredICMSSN"); // o credito que o fornecedor do Simples passa
    impostos["p_icms"] = OuVazio(icms.Numero(simples ? "pCredSN" : "pICMS"));
    impostos["v_icms"] = OuVazio(icms.Numero(simples ? "vCredICMSSN" : "vICMS"));
    for (const auto& campo : { std::pair<const char*, const char*>("v_bc_icms", "vBC"), { "v_bc_st", "vBCST" }, { "p_st", "pICMSST" }, { "v_st", "vICMSST" },
            { "v_bc_fcp_st", "vBCFCPST" }, { "v_fcp_st", "vFCPST" }, { "v_bc_st_ret", "vBCSTRet" }, { "p_st_ret", "pST" }, { "v_st_ret", "vICMSSTRet" },
            { "icms_substituto", "vICMSSubstituto" } }) {
        impostos[campo.first] = OuVazio(icms.Numero(campo.second));
    }
    impostos["v_ipi"] = OuVazio(imposto.Numero("IPI/IPITrib/vIPI"));
    impostos["v_pis"] = OuVazio(imposto.Numero("PIS/*/vPIS"));
    impostos["v_cofins"] = OuVazio(imposto.Numero("COFINS/*/vCOFINS"));
    if (nota.por_fora && cobrado) { // senao eles so estao informados, e o fornecedor nao cobrou
        impostos["v_ibs"] = OuVazio(reforma.Numero("gIBSCBS/vIBS") + reforma.Numero("gIBSCBSMono/vTotIBSMonoItem"));
        impostos["v_cbs"] = OuVazio(reforma.Numero("gIBSCBS/gCBS/vCBS") + reforma.Numero("gIBSCBSMono/vTotCBSMonoItem"));
        impostos["v_is"] = OuVazio(imposto.Numero("IS/vIS"));
    }
}

// Como ClassCompra::Calcular() vai somar.
Decimal ClassImportadorCompra::SomaDosItens(void) const
{
    Decimal soma;
    for (const Grupo& det : nota.dets) {
        Json item = { { "impostos", Json::object() } };
        LerValores(det, item);
        soma += Decimal::DoJson(item.at("valor_total")) - Decimal::DoJson(item.at("desconto"));
        for (const char* campo : { "frete", "seguro", "outras" }) {
            soma += Decimal::DoJson(item.at(campo));
        }
        for (const char* campo : { "v_ipi", "v_st", "v_fcp_st", "v_ibs", "v_cbs", "v_is" }) {
            soma += Decimal::DoJson(item.at("impostos").value(campo, Json()));
        }
    }
    return soma.Arredondar(2);
}

// ---- Compra digitada

static wxString Reais(const Decimal& valor)
{
    return "R$ " + FormatarNumero(valor.Texto(2), 2);
}

std::map<wxString, size_t> ClassImportadorCompra::LigarItens(const wxString& compra) const
{
    ConferirNota();
    const DataSet dados = database.Execute("SELECT modelo, serie, numero, chave, id_empresa, id_fornecedor, v_total FROM compra WHERE u_delete IS NULL AND id = " + database.Escapar(compra));
    const std::vector<wxString>& linha = dados.linhas.at(0);
    const auto igual = [](const wxString& um, const wxString& outro) { // "001" e "1"
        long long a = 0, b = 0;
        return um.ToLongLong(&a) && outro.ToLongLong(&b) && a == b;
    };
    if (linha[3].empty() ? linha[0] != nota.ide.Texto("mod") || !igual(linha[1], nota.ide.Texto("serie")) || !igual(linha[2], nota.ide.Texto("nNF")) : linha[3] != nota.chave) {
        throw ERPException(linha[2] == nota.ide.Texto("nNF") ? wxString::Format(L"Este XML é da %s, com outra chave de acesso, e não a da compra %s.", Nome(), compra) :
            wxString::Format(L"Este XML é da %s, e não da nota %s, que é a da compra %s.", Nome(), linha[2], compra));
    }
    if (Empresa() != linha[4]) {
        throw ERPException(wxString::Format(L"A %s, é para outra empresa, e não para a da compra %s.", Nome(), compra));
    }
    if (!EhDoFornecedor(linha[5])) {
        throw ERPException(wxString::Format(L"A %s, foi emitida por outro CNPJ, e não pelo fornecedor da compra %s.", Nome(), compra));
    }
    const wxString saida = wxString::Format(L"\n\nA nota de devolução precisa dos valores da original, e por isso o ERP não gera a desta compra. Para gerar, estorne a compra, acerte o que foi digitado e efetive "
        L"de novo. Se não der, efetive a devolução sem a nota, e digite a nota em Operações > Fiscais > Notas fiscais.");
    const auto ler = [](const wxString& texto) {
        Decimal numero;
        Decimal::Ler(texto, numero);
        return numero.Arredondar(2);
    };
    if (ler(linha[6]) != nota.Total()) {
        throw ERPException(wxString::Format(L"A compra %s foi digitada com o total de %s, e a nota %s é de %s.", compra, Reais(ler(linha[6])), linha[2], Reais(nota.Total())) + saida);
    }

    // Os que formam o total. Os que a pessoa digita na nota sao divididos entre os itens, e os centavos podem ter ficado em outro.
    static const std::vector<std::pair<std::string, wxString>> nomes = { { "desconto", "desconto" }, { "frete", "frete" }, { "seguro", "seguro" }, { "outras", "outras despesas" },
        { "v_ipi", "IPI" }, { "v_st", "ICMS ST" }, { "v_fcp_st", "FCP da ST" }, { "v_ibs", "IBS" }, { "v_cbs", "CBS" }, { "v_is", "Imposto Seletivo" } };
    const Decimal tolerancia = Decimal(5) / Decimal(100);
    std::vector<Json> da_nota;
    for (const Grupo& det : nota.dets) {
        Json item = { { "impostos", Json::object() } };
        LerValores(det, item);
        da_nota.push_back(item);
    }
    enum { ID, POSICAO, CODIGO, TOTAL, PRODUTO, VALORES };
    wxString colunas;
    for (const auto& nome : nomes) {
        colunas += ", i." + nome.first;
    }
    const DataSet itens = database.Execute("SELECT i.id, i.posicao, i.codigo_fornecedor, i.valor_total, p.nome" + colunas + " FROM compra_item i JOIN produto p ON p.id = i.id_produto "
        "WHERE i.u_delete IS NULL AND i.id_compra = " + database.Escapar(compra) + " ORDER BY i.posicao, i.id");
    std::map<wxString, size_t> ligados;
    std::vector<bool> usado(nota.dets.size());
    const auto mesmo_valor = [&](const std::vector<wxString>& item, size_t indice) { return Decimal::DoJson(da_nota[indice].at("valor_total")).Arredondar(2) == ler(item[TOTAL]); };
    // Antes os que nao deixam duvida: pelo codigo do fornecedor e, depois, pelo lugar na nota.
    const auto ligar = [&](const std::function<bool(const std::vector<wxString>&, size_t)>& serve) {
        for (const auto& item : itens.linhas) {
            if (ligados.count(item[ID]) > 0) {
                continue;
            }
            std::vector<size_t> achados;
            for (size_t i = 0; i < nota.dets.size(); i++) {
                if (!usado[i] && mesmo_valor(item, i) && serve(item, i)) {
                    achados.push_back(i);
                }
            }
            if (achados.size() == 1) {
                ligados[item[ID]] = achados[0];
                usado[achados[0]] = true;
            }
        }
    };
    const auto codigo = [&](const std::vector<wxString>& item, size_t indice) {
        const wxString digitado = wxString(item[CODIGO]).Strip(wxString::both);
        return !digitado.empty() && digitado.IsSameAs(nota.dets[indice].Texto("prod/cProd").Strip(wxString::both), false);
    };
    const auto lugar = [&](const std::vector<wxString>& item, size_t indice) { return igual(item[POSICAO], wxString::Format("%zu", indice + 1)); };
    ligar([&](const auto& item, size_t indice) { return codigo(item, indice) && lugar(item, indice); });
    ligar(codigo);
    ligar(lugar);
    ligar([](const auto&, size_t) { return true; });
    for (const auto& item : itens.linhas) {
        const auto ligado = ligados.find(item[ID]);
        if (ligado == ligados.end()) {
            throw ERPException(wxString::Format(L"O ERP não conseguiu saber qual item da nota %s é \"%s\", digitado com o valor de %s.", linha[2], item[PRODUTO], Reais(ler(item[TOTAL]))) + saida);
        }
        for (size_t i = 0; i < nomes.size(); i++) {
            const Json& valores = da_nota[ligado->second];
            const std::string& nome = nomes[i].first;
            const Decimal certo = Decimal::DoJson(valores.contains(nome) ? valores.at(nome) : valores.at("impostos").value(nome, Json())).Arredondar(2), digitado = ler(item[VALORES + i]);
            if (certo - digitado > tolerancia || digitado - certo > tolerancia) {
                throw ERPException(wxString::Format(L"Em \"%s\", a compra %s tem %s de %s, e a nota %s, %s.", item[PRODUTO], compra, Reais(digitado), nomes[i].second, linha[2], Reais(certo)) + saida);
            }
        }
    }
    return ligados;
}

void ClassImportadorCompra::GravarXMLDevolucao(const wxString& compra) const
{
    const DataSet outra = database.Execute("SELECT id FROM compra WHERE u_delete IS NULL AND chave = " + database.Escapar(nota.chave) + " AND id <> " + database.Escapar(compra) + " LIMIT 1");
    if (!outra.linhas.empty()) {
        throw ERPException(wxString::Format(L"A chave da %s, já está na compra %s.", Nome(), outra.linhas[0][0]));
    }
    database.Execute("UPDATE compra SET xml_devolucao = X'" + ParaHexadecimal(xml) + "', chave = " + database.Escapar(nota.chave) + ", u_edit = " + SqlUsuario() + ", ts_edit = " +
        database.SqlAgora() + " WHERE xml IS NULL AND id = " + database.Escapar(compra));
}

// ---- Compra

Json ClassImportadorCompra::LerItem(const ClassCadastro& cadastro, size_t indice) const
{
    const Grupo& det = nota.dets[indice];
    const Grupo prod = det.Abrir("prod");
    Json item = cadastro.NovoItem(ITENS);
    item["posicao"] = indice + 1;
    item["codigo_fornecedor"] = ParaJson(prod.Texto("cProd").Left(60));
    item["unidade"] = ParaJson(prod.Texto("uCom").Left(6));
    item["descricao"] = ParaJson(prod.Texto("xProd").Left(120));
    item["quantidade"] = prod.Numero("qCom").Json();
    item["ncm"] = ParaJson(prod.Texto("NCM").Left(8));
    item["cfop"] = ParaJson(prod.Texto("CFOP").Left(4));
    item["gtin"] = ParaJson(GTIN(prod, "cEAN"));
    item["info_adicional"] = ParaJson(det.Texto("infAdProd").Left(500));
    LerValores(det, item);
    item["fator"] = 1;
    item["lotes"] = LotesDaNota(indice, Decimal(1));
    return item;
}

void ClassImportadorCompra::Preencher(const ClassCadastro& cadastro, Json& compra, const wxString& fornecedor)
{
    avisos.clear();
    const wxString empresa = Empresa();
    const std::optional<ClassCompra::Chave> chave = ClassCompra::LerChave(nota.chave);
    if (!chave) {
        throw ERPException(L"A chave de acesso que está no XML não está certa.");
    }
    compra["modelo"] = nota.ide.Texto("mod").utf8_string();
    compra["serie"] = chave->serie.utf8_string();
    compra["numero"] = std::stoll(chave->numero.utf8_string());
    compra["chave"] = nota.chave.utf8_string();
    compra["data_emissao"] = nota.ide.Texto("dhEmi").Left(10).utf8_string();
    cadastro.PorColuna(compra, { "id_empresa", empresa });
    cadastro.PorColuna(compra, { "id_fornecedor", fornecedor });
    cadastro.PorColuna(compra, { "id_local", regras.LocalUnico(empresa) });
    cadastro.PorColuna(compra, { "id_plano_contas", regras.PlanoSugerido(fornecedor) });
    const DataSet manifesto = database.Execute("SELECT id, manifestacao FROM manifesto WHERE u_delete IS NULL AND id_empresa = " + database.Escapar(empresa) + " AND chave = " +
        database.Escapar(nota.chave) + " LIMIT 1");
    compra["id_manifesto"] = manifesto.linhas.empty() ? Json() : Json(std::stoll(manifesto.linhas[0][0].utf8_string()));
    if (!manifesto.linhas.empty() && (manifesto.linhas[0][1] == ClassManifesto::NAO_REALIZADA || manifesto.linhas[0][1] == ClassManifesto::DESCONHECIMENTO)) {
        avisos.push_back(L"Na Sefaz, a empresa registrou \"" + ClassManifesto::Nome(manifesto.linhas[0][1]) + L"\" para esta nota. Confira se ela deve mesmo entrar.");
    }

    const bool atualiza_custo = regras.AtualizaCusto(empresa);
    for (size_t i = 0; i < nota.dets.size(); i++) {
        Json item = LerItem(cadastro, i);
        const wxString produto = ProdutoDaNota(i, fornecedor);
        item["atualiza_custo"] = atualiza_custo && Decimal::DoJson(item.at("valor_total")) > 0; // o brinde nao zera o custo
        if (!produto.empty()) {
            PorProduto(cadastro, item, i, produto);
        }
        AvisarItem(item, i);
        compra["itens"].push_back(item);
    }
    regras.Calcular(compra);
    if (!bate) {
        avisos.push_back(wxString::Format(L"O total da nota é %s, e a soma dos itens é %s. Os valores ficaram livres, para você acertar.",
            FormatarNumero(nota.Total().Texto(2), 2), FormatarNumero(Decimal::DoJson(compra.at("valores").at("v_total")).Texto(2), 2)));
    }
    PreencherFinanceiro(cadastro, compra);
}

void ClassImportadorCompra::AvisarItem(const Json& item, size_t indice)
{
    const Grupo prod = nota.dets[indice].Abrir("prod");
    const wxString nome = wxString::Format(L"Item %zu, \"%s\": ", indice + 1, Texto(item, "/descricao")), produto = Texto(item, "/produto/id");
    if (prod.Texto("indTot") == "0") {
        avisos.push_back(nome + L"o valor não soma no total da nota, e ele entra com o custo zero.");
    }
    if (!produto.empty() && !LerFator(indice, produto).certo) {
        avisos.push_back(nome + wxString::Format(L"a nota vem em %s, e o produto é em %s. Confira o fator.", prod.Texto("uCom"), Texto(item, "/produto/un")));
    }
    Decimal soma;
    for (const Json& lote : item.at("lotes")) {
        soma += Decimal::DoJson(lote.at("quantidade"));
    }
    if (!item.at("lotes").empty() && soma != (Decimal::DoJson(item.at("quantidade")) * Decimal::DoJson(item.at("fator"))).Arredondar(CASAS_ESTOQUE)) {
        avisos.push_back(nome + L"a soma dos lotes da nota não é igual à quantidade do item. Acerte na aba Lotes.");
    }
}

void ClassImportadorCompra::PreencherFinanceiro(const ClassCadastro& cadastro, Json& compra)
{
    const std::vector<Grupo> duplicatas = nota.nota.Abrir("cobr").Filhos("dup"), pagamentos = nota.nota.Abrir("pag").Filhos("detPag");
    const Decimal total = Decimal::DoJson(compra.at("valores").at("v_total"));
    bool paga = pagamentos.empty();
    wxString forma = pagamentos.empty() ? wxString() : pagamentos[0].Texto("tPag");
    for (const Grupo& pagamento : pagamentos) {
        paga = paga || pagamento.Texto("tPag") != "90";
        forma = forma == pagamento.Texto("tPag") ? forma : wxString();
    }
    compra["financeiro"]["gera_financeiro"] = total > 0 && (paga || !duplicatas.empty()); // a bonificacao nao tem pagamento
    if (compra["financeiro"]["gera_financeiro"] != true) {
        return;
    }
    const DataSet formas = database.Execute("SELECT id FROM forma_pagamento WHERE u_delete IS NULL AND ativo = 1 AND forma = " + database.Escapar(forma) + " LIMIT 2");
    if (formas.linhas.size() == 1) {
        cadastro.PorColuna(compra, { "id_forma_pagamento", formas.linhas[0][0] });
    }
    const auto incluir = [&](const wxString& numero, const wxString& vencimento, const Decimal& valor) {
        Json parcela = cadastro.NovoItem(PARCELAS);
        parcela["numero"] = ParaJson(numero.Left(60));
        parcela["data_vencimento"] = ParaJson(vencimento.Left(10));
        parcela["valor"] = valor.Json();
        compra["financeiro"]["parcelas"].push_back(parcela);
    };
    bool sem_vencimento = duplicatas.empty();
    for (const Grupo& duplicata : duplicatas) {
        incluir(duplicata.Texto("nDup"), duplicata.Texto("dVenc"), duplicata.Numero("vDup"));
        sem_vencimento = sem_vencimento || !duplicata.Tem("dVenc");
    }
    if (duplicatas.empty()) {
        incluir(wxString(), wxString(), total);
    }
    if (sem_vencimento) {
        avisos.push_back(duplicatas.empty() ? L"A nota não traz as duplicatas. O ERP pôs uma parcela com o total: preencha o vencimento, ou use Gerar parcelas." :
            L"Uma duplicata da nota está sem o vencimento. Preencha na aba Financeiro.");
    }
}

// ---- Produtos

std::vector<std::pair<wxString, wxString>> ClassImportadorCompra::PedidosCitados(void) const
{
    std::vector<std::pair<wxString, wxString>> citados;
    for (const Grupo& det : nota.dets) {
        citados.push_back({ det.Texto("prod/xPed").Strip(wxString::both), det.Texto("prod/nItemPed").Strip(wxString::both) });
    }
    return citados;
}

// O codigo de barras ja disse qual e. Kit e composto nao sao comprados.
static wxString SeComprado(ClassDatabase& database, const std::optional<ClassCompra::Ligacao>& ligacao)
{
    return !ligacao || database.Execute("SELECT 1 FROM produto WHERE tipo NOT IN ('K', 'C') AND id = " + database.Escapar(ligacao->produto)).linhas.empty() ?
        wxString() : ligacao->produto;
}

wxString ClassImportadorCompra::ProdutoDaNota(size_t indice, const wxString& fornecedor) const
{
    const Grupo prod = nota.dets[indice].Abrir("prod");
    for (const std::optional<ClassCompra::Ligacao>& ligacao : { regras.DoCodigo(fornecedor, prod.Texto("cProd"), prod.Texto("uCom")),
            regras.DoGTIN(GTIN(prod, "cEAN")), regras.DoGTIN(GTIN(prod, "cEANTrib")) }) {
        const wxString produto = SeComprado(database, ligacao);
        if (!produto.empty()) {
            return produto;
        }
    }
    return wxString();
}

ClassImportadorCompra::FatorLido ClassImportadorCompra::LerFator(size_t indice, const wxString& produto) const
{
    const Grupo prod = nota.dets[indice].Abrir("prod");
    const wxString unidade = prod.Texto("uCom"), tributavel = prod.Texto("uTrib");
    const auto ler = [](const wxString& texto) {
        Decimal numero;
        return Decimal::Ler(texto, numero) ? numero : Decimal();
    };
    // Como ele veio da ultima vez.
    std::optional<ClassCompra::Ligacao> ligacao = regras.DoCodigo(Fornecedor(), prod.Texto("cProd"), unidade);
    if (ligacao && ligacao->produto == produto && ler(ligacao->fator) > 0) {
        return { ler(ligacao->fator), true };
    }
    // Pela embalagem, que o codigo de barras ou a unidade da nota dizem qual e.
    ligacao = regras.DoGTIN(GTIN(prod, "cEAN"));
    if (ligacao && ligacao->produto == produto && ler(ligacao->fator) > 1) {
        return { ler(ligacao->fator), true };
    }
    const Decimal da_unidade = ler(regras.FatorDaUnidade(produto, unidade));
    if (da_unidade > 0) {
        return { da_unidade, true };
    }
    // Pela quantidade tributavel, que costuma vir na unidade de venda.
    const Decimal quantidade = prod.Numero("qCom"), quantidade_tributavel = prod.Numero("qTrib");
    Decimal de_cada = ler(regras.FatorDaUnidade(produto, tributavel));
    ligacao = regras.DoGTIN(GTIN(prod, "cEANTrib"));
    if (de_cada.Sinal() <= 0 && ligacao && ligacao->produto == produto && quantidade_tributavel != quantidade) {
        de_cada = ler(ligacao->fator);
    }
    if (de_cada > 0 && quantidade > 0 && quantidade_tributavel > 0) {
        return { (quantidade_tributavel * de_cada / quantidade).Arredondar(CASAS_FATOR), true };
    }
    return { Decimal(1), false };
}

void ClassImportadorCompra::PorProduto(const ClassCadastro& cadastro, Json& item, size_t indice, const wxString& produto) const
{
    const Decimal antes = Decimal::DoJson(item.at("fator")), fator = Fator(indice, produto);
    item["produto"] = cadastro.LerLookup(cadastro.Estrutura().at("campos").at("itens").at("campos").at("produto"), produto);
    item["fator"] = fator.Json();
    item["lotes"] = Lotes(indice, item.at("lotes"), antes, fator);
}

void ClassImportadorCompra::CompletarIguais(const ClassCadastro& cadastro, Json& itens) const
{
    const auto chave = [](const Json& item) { return Texto(item, "/codigo_fornecedor").Lower() + "\n" + Texto(item, "/unidade").Lower(); };
    std::map<wxString, const Json*> com_produto;
    for (const Json& item : itens) {
        if (!Texto(item, "/produto/id").empty() && !Texto(item, "/codigo_fornecedor").empty()) {
            com_produto.insert({ chave(item), &item });
        }
    }
    for (size_t i = 0; i < itens.size() && i < nota.dets.size(); i++) {
        const auto igual = com_produto.find(chave(itens[i]));
        if (!Texto(itens[i], "/produto/id").empty() || igual == com_produto.end()) {
            continue;
        }
        const Decimal antes = Decimal::DoJson(itens[i].at("fator")), fator = Decimal::DoJson(igual->second->at("fator")); // pode ter sido digitado
        itens[i]["produto"] = igual->second->at("produto");
        itens[i]["fator"] = fator.Json();
        itens[i]["lotes"] = Lotes(i, itens[i].at("lotes"), antes, fator);
    }
}

wxString ClassImportadorCompra::IdDaUnidade(const wxString& sigla) const
{
    const DataSet dados = database.Execute("SELECT id FROM unidade WHERE u_delete IS NULL AND " + database.SqlMinusculas("sigla") + " = " +
        database.SqlMinusculas(database.Escapar(sigla)) + " ORDER BY id LIMIT 1");
    return sigla.empty() || dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

// O estoque fica na unidade tributavel, que e a menor, e a outra vira uma embalagem.
void ClassImportadorCompra::PreencherProduto(Json& registro, size_t indice) const
{
    const ClassCadastro cadastro("produto", database);
    const Grupo prod = nota.dets[indice].Abrir("prod");
    const wxString comercial = IdDaUnidade(prod.Texto("uCom")), tributavel = IdDaUnidade(prod.Texto("uTrib"));
    const Decimal fator = prod.Numero("qCom") > 0 ? (prod.Numero("qTrib") / prod.Numero("qCom")).Arredondar(CASAS_FATOR) : Decimal(1);
    const bool embalagem = !tributavel.empty() && tributavel != comercial && fator > 1;
    registro["nome"] = prod.Texto("xProd").Left(120).utf8_string();
    registro["gtin"] = ParaJson(GTIN(prod, embalagem ? "cEANTrib" : "cEAN"));
    cadastro.PorColuna(registro, { "id_unidade", embalagem || comercial.empty() ? tributavel : comercial });
    if (embalagem && !comercial.empty()) {
        Json item = cadastro.NovoItem(Caminho("/embalagens"));
        item["unidade"] = cadastro.LerLookup(cadastro.Estrutura().at("campos").at("embalagens").at("campos").at("unidade"), comercial);
        item["fator"] = fator.Json();
        item["gtin"] = GTIN(prod, "cEAN") == GTIN(prod, "cEANTrib") ? Json() : ParaJson(GTIN(prod, "cEAN"));
        registro["embalagens"].push_back(item);
    }
    const DataSet familia = database.Execute("SELECT f.id FROM familia_tributaria f JOIN ncm n ON n.id = f.id_ncm WHERE f.u_delete IS NULL AND n.codigo = " +
        database.Escapar(prod.Texto("NCM")) + " LIMIT 2");
    if (familia.linhas.size() == 1) { // o NCM do produto e o dela
        cadastro.PorColuna(registro, { "id_familia_tributaria", familia.linhas[0][0] });
    }
    const std::vector<Grupo> lotes = prod.Filhos("rastro");
    if (!lotes.empty()) {
        registro["controle_lote"] = std::all_of(lotes.begin(), lotes.end(), [](const Grupo& lote) { return lote.Tem("dVal"); }) ? "V" : "L";
    }
}

// ---- Lotes

static Decimal Quantidade(const Json& lote)
{
    return Decimal::DoJson(lote.at("quantidade"));
}

static Decimal Somar(const Json& lotes)
{
    Decimal soma;
    for (const Json& lote : lotes) {
        soma += Quantidade(lote);
    }
    return soma;
}

// Multiplica a quantidade de cada um. Com "total", o que sobrar dos arredondamentos fica no ultimo.
static void Converter(Json& lotes, const Decimal& vezes, const Decimal& dividido, const Decimal* total)
{
    Decimal soma;
    for (size_t i = 0; i < lotes.size(); i++) {
        const bool ultimo = total && i + 1 == lotes.size();
        const Decimal quantidade = ultimo ? *total - soma : (Quantidade(lotes[i]) * vezes / dividido).Arredondar(CASAS_ESTOQUE);
        lotes[i]["quantidade"] = quantidade.Json();
        soma += quantidade;
    }
}

// A quantidade dos lotes vem na unidade comercial ou na tributavel, e ha quem ponha a de venda. Quem diz e a soma deles.
Json ClassImportadorCompra::LotesDaNota(size_t indice, const Decimal& fator) const
{
    const Grupo prod = nota.dets[indice].Abrir("prod");
    Json lotes = Json::array();
    for (const Grupo& rastro : prod.Filhos("rastro")) {
        const Json lote = { { "lote", ParaJson(rastro.Texto("nLote").Left(20)) }, { "fabricacao", ParaJson(rastro.Texto("dFab").Left(10)) },
            { "validade", ParaJson(rastro.Texto("dVal").Left(10)) }, { "quantidade", rastro.Numero("qLote").Json() } };
        const auto igual = std::find_if(lotes.begin(), lotes.end(), [&](const Json& outro) {
            return Texto(outro, "/lote").Lower() == Texto(lote, "/lote").Lower() && outro.at("validade") == lote.at("validade"); });
        if (igual == lotes.end()) {
            lotes.push_back(lote);
        }
        else {
            (*igual)["quantidade"] = (Quantidade(*igual) + Quantidade(lote)).Json();
        }
    }
    const Decimal comercial = prod.Numero("qCom"), tributavel = prod.Numero("qTrib"), soma = Somar(lotes), estoque = (comercial * fator).Arredondar(CASAS_ESTOQUE);
    if (soma == comercial || (soma == tributavel && soma > 0)) {
        Converter(lotes, fator * comercial, soma, &estoque);
    }
    else if (soma != estoque) {
        Converter(lotes, fator, Decimal(1), nullptr);
    }
    return lotes;
}

static bool Iguais(const Json& uns, const Json& outros)
{
    return uns.size() == outros.size() && std::equal(uns.begin(), uns.end(), outros.begin(), [](const Json& um, const Json& outro) {
        return Quantidade(um) == Quantidade(outro) && Texto(um, "/lote") == Texto(outro, "/lote") && Texto(um, "/fabricacao") == Texto(outro, "/fabricacao") &&
            Texto(um, "/validade") == Texto(outro, "/validade"); });
}

Json ClassImportadorCompra::Lotes(size_t indice, const Json& atuais, const Decimal& de, const Decimal& para) const
{
    if (indice >= nota.dets.size() || atuais.empty() || de.Sinal() <= 0 || para.Sinal() <= 0) {
        return atuais;
    }
    if (Iguais(atuais, LotesDaNota(indice, de))) { // ninguem mexeu: parte da nota, sem arredondar duas vezes
        return LotesDaNota(indice, para);
    }
    const Decimal quantidade = nota.dets[indice].Numero("prod/qCom"), total = (quantidade * para).Arredondar(CASAS_ESTOQUE);
    Json lotes = atuais;
    Converter(lotes, para, de, Somar(atuais) == (quantidade * de).Arredondar(CASAS_ESTOQUE) ? &total : nullptr);
    return lotes;
}

std::vector<ClassImportadorCompra::SemControle> ClassImportadorCompra::ProdutosSemControle(const Json& itens) const
{
    std::map<wxString, bool> validades; // de cada produto com lote: se todos tem a validade
    for (const Json& item : itens) {
        const wxString produto = Texto(item, "/produto/id");
        for (const Json& lote : item.at("lotes")) {
            if (!produto.empty()) {
                const auto achado = validades.insert({ produto, true }).first;
                achado->second = achado->second && !Texto(lote, "/validade").empty();
            }
        }
    }
    std::vector<SemControle> produtos;
    for (const auto& produto : validades) {
        const ClassCompra::Controle controle = regras.ControleDoProduto(produto.first);
        if (controle.estoque && controle.lote == "N" && ClassEstoque(database).OndeTemSaldo("produto", produto.first).empty()) {
            produtos.push_back({ produto.first, regras.DadosDoProduto(produto.first)->nome, produto.second });
        }
    }
    return produtos;
}

void ClassImportadorCompra::LigarControle(const std::vector<SemControle>& produtos) const
{
    Transacao transacao(database);
    for (const SemControle& produto : produtos) {
        const wxString saldo = ClassEstoque(database).OndeTemSaldo("produto", produto.produto);
        if (!saldo.empty()) {
            throw ERPException(wxString::Format(L"O controle de lote de \"%s\" não pode mudar enquanto o produto tem estoque: %s.", produto.nome, saldo));
        }
        database.Execute(wxString("UPDATE produto SET controle_lote = '") + (produto.validade ? "V" : "L") + "', u_edit = " + SqlUsuario() + ", ts_edit = " +
            database.SqlAgora() + " WHERE controle_lote = 'N' AND id = " + database.Escapar(produto.produto));
    }
    transacao.Confirmar();
}
