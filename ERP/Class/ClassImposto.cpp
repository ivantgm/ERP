#include "ClassImposto.h"
#include "ClassException.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/arrstr.h>
#include <algorithm>

using Json = ClassImposto::Json;

static const char* GRUPOS[] = { "icms", "ipi", "pis", "cofins", "reforma" };

static bool Um(const wxString& texto, std::initializer_list<const char*> opcoes)
{
    return std::any_of(opcoes.begin(), opcoes.end(), [&](const char* opcao) { return texto == opcao; });
}

static wxString Texto(const Json& objeto, const std::string& campo)
{
    const auto valor = objeto.find(campo);
    return valor != objeto.end() ? TextoDoJson(*valor).Strip(wxString::both) : wxString();
}

static Decimal Numero(const wxString& texto, const Decimal& vazio = 0)
{
    Decimal numero;
    return Decimal::Ler(texto, numero) ? numero : vazio;
}

static Decimal NaoNegativo(const Decimal& valor)
{
    return valor.Sinal() < 0 ? Decimal() : valor;
}

static Json Inteiro(const wxString& texto)
{
    long long numero = 0;
    return texto.ToLongLong(&numero) ? Json(numero) : Json();
}

// ---- O que a pessoa mudou

bool ClassImposto::EhImposto(const Json::json_pointer& campo)
{
    const std::string caminho = campo.to_string();
    return caminho == "/cfop" || std::any_of(std::begin(GRUPOS), std::end(GRUPOS), [&](const char* grupo) {
        return caminho.rfind(std::string("/") + grupo + "/", 0) == 0;
    });
}

std::string ClassImposto::NomeDoCampo(const Json::json_pointer& campo)
{
    std::string nome = campo.to_string().substr(1);
    std::replace(nome.begin(), nome.end(), '/', '.');
    return nome;
}

ClassImposto::Alterados ClassImposto::LerAlterados(const Json& item)
{
    Alterados alterados;
    for (const wxString& campo : wxSplit(Texto(item, "alterados"), ' ')) {
        if (!campo.empty()) {
            alterados.insert(campo.utf8_string());
        }
    }
    return alterados;
}

void ClassImposto::PorAlterados(Json& item, const Alterados& alterados)
{
    std::string texto;
    for (const std::string& campo : alterados) {
        texto += (texto.empty() ? "" : " ") + campo;
    }
    item["alterados"] = texto;
}

bool ClassImposto::EhValor(const std::string& campo)
{
    return (campo[0] == 'v' || campo[0] == 'q') && campo != "vUnid" && campo != "vAliqProd";
}

// Os campos de um dos objetos do item, sem trocar os que a pessoa mudou.
struct ClassImposto::Grupo
{
    Json& campos;
    const std::string nome;
    const Alterados& alterados;

    bool Alterado(const std::string& campo) const { return alterados.count(nome + "." + campo) > 0; }
    bool Vazio(const std::string& campo) const { return Ler(campo).empty(); }
    // Em um lookup, o codigo.
    wxString Ler(const std::string& campo) const
    {
        const auto valor = campos.find(campo);
        return valor == campos.end() ? wxString() : valor->is_object() ? Texto(*valor, "codigo") : Texto(campos, campo);
    }
    Decimal Valor(const std::string& campo) const { return Numero(Ler(campo)); }

    void Por(const std::string& campo, const Json& valor)
    {
        if (!Alterado(campo)) {
            campos[campo] = valor;
        }
    }
    void Por(const std::string& campo, const wxString& texto) { Por(campo, Json(texto.utf8_string())); }
    // Devolvem o que ficou no campo, que pode ser o que a pessoa digitou.
    Decimal PorValor(const std::string& campo, const Decimal& valor, int casas = 2)
    {
        Por(campo, valor.Arredondar(casas).Json());
        return Valor(campo);
    }
    Decimal PorPercentual(const std::string& campo, const Decimal& valor) { return PorValor(campo, valor, 4); }

    void Limpar(void)
    {
        for (auto& campo : campos.items()) {
            if (Alterado(campo.key())) {
                continue;
            }
            Json& valor = campo.value();
            if (valor.is_object()) { // lookup
                for (auto& parte : valor.items()) {
                    parte.value() = parte.value().is_string() ? Json("") : Json();
                }
            }
            else {
                valor = valor.is_string() ? Json("") : valor.is_boolean() ? Json(false) : Json();
            }
        }
    }
};

void ClassImposto::Esvaziar(Json& item)
{
    const Alterados alterados = LerAlterados(item);
    for (const char* grupo : GRUPOS) {
        Grupo{ item.at(grupo), grupo, alterados }.Limpar();
    }
}

struct ClassImposto::Conta
{
    Json& item;
    Alterados alterados;
    Linha produto, regra;
    Decimal quantidade;
    Decimal valor;    // o total do item com desconto, frete, seguro e outras despesas
    Decimal por_fora; // IBS, CBS e Seletivo que entram na base do ICMS
    Decimal acerto;   // centavos a mais no IBS e na CBS, para fechar com o preco que ja os tem
    // Ja calculados:
    Decimal ipi;
    Decimal icms; // com o FCP e o Difal: o que sai da base dos outros impostos
    Decimal fcp;  // a parte dele que e do Fundo de Combate a Pobreza
    Decimal pis_cofins, seletivo, ibs_cbs;

    Grupo Abrir(const char* nome) { return { item.at(nome), nome, alterados }; }
    const wxString& Regra(const std::string& campo) { return regra[campo]; } // vazio se nao houver regra
};

// ---- O que vem dos cadastros

void ClassImposto::Avisar(const wxString& aviso)
{
    if (std::find(avisos.begin(), avisos.end(), aviso) == avisos.end()) {
        avisos.push_back(aviso);
    }
}

void ClassImposto::Esquecer(void)
{
    lidos.clear();
}

ClassImposto::Linha ClassImposto::Ler(const wxString& sql)
{
    const auto lido = lidos.find(sql);
    if (lido != lidos.end()) {
        return lido->second;
    }
    const DataSet dados = database.Execute(sql);
    Linha linha;
    for (size_t i = 0; i < dados.colunas.size() && !dados.linhas.empty(); i++) {
        linha[dados.colunas[i].nome.utf8_string()] = dados.linhas[0][i];
    }
    return lidos[sql] = linha;
}

wxString ClassImposto::NoPeriodo(void) const
{
    const wxString dia = database.Escapar(emissao);
    return "vigencia_inicio <= " + dia + " AND (vigencia_fim IS NULL OR vigencia_fim >= " + dia + ")";
}

// Entre as que servem, a que tem mais condicoes preenchidas. No empate, vale primeiro o estado de destino,
// depois o destinatario.
ClassImposto::Linha ClassImposto::LerRegra(const Linha& produto, bool avisar)
{
    const wxString familia = produto.at("id_familia");
    if (familia.empty()) {
        if (avisar) {
            Avisar(wxString::Format(L"O produto \"%s\" está sem a família tributária, que tem as regras dos impostos.", produto.at("nome")));
        }
        return {};
    }
    const auto lookup = [](const char* campo, const char* tabela) {
        const wxString apelido = wxString("t_") + campo;
        return std::make_pair(wxString::Format(", %s.codigo AS %s_codigo, %s.descricao AS %s_descricao", apelido, campo, apelido, campo),
            wxString::Format(" LEFT JOIN %s %s ON %s.id = r.id_%s", tabela, apelido, apelido, campo));
    };
    wxString campos, tabelas;
    for (const auto& parte : { lookup("cfop", "cfop"), lookup("cclasstrib", "cclasstrib"), lookup("cclasstrib_reg", "cclasstrib"),
            lookup("cclasstrib_is", "cclasstrib_is") }) {
        campos += parte.first;
        tabelas += parte.second;
    }
    wxString periodo = NoPeriodo();
    periodo.Replace("vigencia_", "r.vigencia_");
    Linha regra = Ler("SELECT r.*" + campos + " FROM familia_tributaria_regra r" + tabelas + " WHERE r.u_delete IS NULL"
        " AND r.id_familia_tributaria = " + familia + " AND r.id_natureza = " + database.Escapar(natureza) +
        " AND r.regime = " + database.Escapar(regime) + " AND r.destino = '" + (interestadual ? "F" : "D") + "'"
        " AND COALESCE(r.uf_origem, '') IN ('', " + database.Escapar(uf_origem) + ")"
        " AND COALESCE(r.uf_destino, '') IN ('', " + database.Escapar(uf_destino) + ")"
        " AND r.destinatario IN ('T', " + database.Escapar(destinatario) + ") AND " + periodo +
        " ORDER BY CASE WHEN COALESCE(r.uf_origem, '') = '' THEN 0 ELSE 1 END + CASE WHEN COALESCE(r.uf_destino, '') = '' THEN 0 ELSE 1 END +"
        " CASE WHEN r.destinatario = 'T' THEN 0 ELSE 1 END DESC, CASE WHEN COALESCE(r.uf_destino, '') = '' THEN 1 ELSE 0 END,"
        " CASE WHEN r.destinatario = 'T' THEN 1 ELSE 0 END, r.id LIMIT 1");
    if (regra.empty() && avisar) {
        Avisar(wxString::Format(L"A família tributária \"%s\" não tem regra para %s, regime %s, de %s para %s, para %s, em %s. Os impostos de \"%s\" ficaram sem calcular.",
            produto.at("familia"), nome_natureza, regime == "S" ? "Simples" : "Normal", uf_origem, uf_destino,
            destinatario == "N" ? L"consumidor não contribuinte" : destinatario == "C" ? L"consumidor contribuinte" : L"revenda",
            DataNaTela(emissao.utf8_string()), produto.at("nome")));
    }
    return regra;
}

ClassImposto::Linha ClassImposto::AliquotaDoEstado(const wxString& uf)
{
    Linha linha = Ler("SELECT aliq_interna, aliq_fcp FROM aliquota_icms_uf WHERE u_delete IS NULL AND uf = " + database.Escapar(uf) +
        " AND " + NoPeriodo() + " ORDER BY vigencia_inicio DESC LIMIT 1");
    if (linha.empty()) {
        Avisar(wxString::Format(L"Falta a alíquota de ICMS do estado \"%s\", em Cadastros > Fiscal.", uf));
    }
    return linha;
}

// A do municipio de quem recebe vale mais que a do estado, e esta mais que a geral.
ClassImposto::Linha ClassImposto::AliquotaIBSCBS(void)
{
    return Ler("SELECT aliq_ibs_uf, aliq_ibs_mun, aliq_cbs, cobrado FROM aliquota_ibs_cbs WHERE u_delete IS NULL AND " + NoPeriodo() +
        " AND (id_municipio IS NULL OR id_municipio = " + database.Escapar(municipio.empty() ? wxString("0") : municipio) + ")"
        " AND COALESCE(uf, '') IN ('', " + database.Escapar(uf_destino) + ")"
        " ORDER BY CASE WHEN id_municipio IS NULL THEN 1 ELSE 0 END, CASE WHEN COALESCE(uf, '') = '' THEN 1 ELSE 0 END, vigencia_inicio DESC LIMIT 1");
}

ClassImposto::Linha ClassImposto::DoSimples(const wxString& atividade)
{
    const Linha linha = Ler("SELECT aliq_cred_icms, aliq_ibs, aliq_cbs FROM empresa_simples WHERE u_delete IS NULL AND id_empresa = " +
        database.Escapar(empresa) + " AND ativ_sn = " + database.Escapar(atividade) + " AND competencia = " + database.Escapar(emissao.Left(8) + "01") +
        " LIMIT 1");
    if (linha.empty()) {
        Avisar(wxString::Format(L"Faltam os percentuais do Simples de %s, da atividade \"%s\", na aba Fiscal da empresa.",
            emissao.Mid(5, 2) + "/" + emissao.Left(4), atividade));
    }
    return linha;
}

// Resolucoes do Senado 22/1989 e 13/2012.
Decimal ClassImposto::Interestadual(const wxString& origem) const
{
    if (Um(origem, { "1", "2", "3", "8" })) {
        return 4;
    }
    const auto sul_sudeste = [](const wxString& uf) { return Um(uf, { "SP", "RJ", "MG", "PR", "SC", "RS" }); }; // o ES fica de fora
    const wxString& de = compra_devolvida ? uf_destino : uf_origem; // a devolucao usa a da compra, que veio de la
    const wxString& para = compra_devolvida ? uf_origem : uf_destino;
    return sul_sudeste(de) && !sul_sudeste(para) ? 7 : 12;
}

// ---- A nota

ClassImposto::Linha ClassImposto::LerOriginal(const Json& nota)
{
    const auto referencias = nota.find("referencias");
    if (referencias == nota.end() || referencias->size() != 1) {
        return {};
    }
    const wxString chave = Texto(referencias->at(0), "chave");
    if (chave.length() != 44) {
        return {};
    }
    Linha original = Ler("SELECT id_natureza, data_emissao, modelo, presenca, mod_frete, entrega_outro, "
        "CASE WHEN entrega_outro = 1 THEN entrega_id_municipio ELSE dest_id_municipio END AS id_municipio "
        "FROM nota_fiscal WHERE u_delete IS NULL AND id_empresa = " + database.Escapar(empresa) + " AND chave = " + database.Escapar(chave) + " LIMIT 1");
    da_original = !original.empty();
    if (!da_original) { // de outro programa: a chave tem o mes dela
        const wxString mes = "20" + chave.Mid(2, 2) + "-" + chave.Mid(4, 2) + "-01";
        original["data_emissao"] = mes < emissao ? mes : emissao;
    }
    return original;
}

void ClassImposto::SetNota(const Json& nota)
{
    const auto ler = [&](const char* caminho) {
        const Json::json_pointer campo(caminho);
        return nota.contains(campo) ? TextoDoJson(nota.at(campo)).Strip(wxString::both) : wxString();
    };
    avisos.clear();
    pronta = false;
    complementar = da_original = devolucao = false;
    cobra = false;
    preco_com_ibs_cbs = false;
    empresa = ler("/empresa/id");
    emissao = ler("/data_emissao").Left(10);
    natureza = ler("/natureza/id");
    if (empresa.empty() || natureza.empty() || emissao.length() != 10) {
        Avisar(L"Preencha a empresa, a natureza da operação e a data de emissão da nota, para o ERP calcular os impostos.");
        return;
    }
    Linha da_empresa = Ler("SELECT crt, regime_ibs_cbs, icms_sem_ibs_cbs, preco_com_ibs_cbs FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    preco_com_ibs_cbs = da_empresa["preco_com_ibs_cbs"] == "1";
    const wxString crt = da_empresa["crt"];
    if (crt.empty()) {
        return; // quem avisa e ClassNotaFiscal::Regime()
    }
    pronta = true;
    regime = Um(crt, { "1", "4" }) ? "S" : "N";
    sem_ibs_cbs_no_icms = da_empresa["icms_sem_ibs_cbs"] == "1";

    const wxString id_devolucao = ler("/id_devolucao");
    if (!id_devolucao.empty()) {
        devolucao = true;
        // O fornecedor os somou ao preco. Antes da cobranca, eles so estao informados.
        cobra = Numero(Ler("SELECT COALESCE(v_ibs, 0) + COALESCE(v_cbs, 0) + COALESCE(v_is, 0) AS por_fora FROM devolucao_compra WHERE id = " +
            database.Escapar(id_devolucao))["por_fora"]).Sinal() > 0;
        return;
    }

    Linha da_natureza = Ler("SELECT nome, tipo, finalidade FROM natureza_operacao WHERE id = " + database.Escapar(natureza));
    complementar = da_natureza["finalidade"] == "2";
    Linha original = complementar ? LerOriginal(nota) : Linha();
    if (!original.empty()) {
        emissao = original["data_emissao"].Left(10);
    }
    if (da_original) {
        natureza = original["id_natureza"];
        da_natureza = Ler("SELECT nome, tipo FROM natureza_operacao WHERE id = " + database.Escapar(natureza));
    }
    nome_natureza = da_natureza["nome"];
    compra_devolvida = da_natureza["tipo"] == "C";

    Linha endereco = Ler("SELECT e.id_municipio, m.uf FROM pessoa_endereco e LEFT JOIN municipio m ON m.id = e.id_municipio "
        "WHERE e.u_delete IS NULL AND e.id_pessoa = " + database.Escapar(empresa) + " ORDER BY e.padrao DESC, e.id LIMIT 1");
    uf_origem = uf_destino = endereco["uf"];
    municipio = endereco["id_municipio"];
    if (uf_origem.empty()) {
        Avisar(L"A empresa está sem o município no endereço, e os impostos dependem do estado dela.");
    }

    // Quem compra no balcao leva a mercadoria ali: a venda e dentro do estado, more onde morar. Se quem vende
    // manda entregar, ou se o cliente e contribuinte, vale o estado dele (resposta a consulta 27837/2023, de SP).
    consumidor_final = ler("/consumidor_final") == "Sim";
    const wxString contribuinte = ler("/destinatario/indicador_ie");
    const bool outro_local = da_original ? original["entrega_outro"] == "1" : ler("/entrega/outro") == "Sim";
    const bool levou = (da_original ? original["presenca"] : ler("/presenca")) == "1" && !outro_local &&
        !Um(da_original ? original["mod_frete"] : ler("/transporte/mod_frete"), { "0", "3" });
    nfce = (da_original ? original["modelo"] : ler("/modelo")) == "65"; // as regras dela valem para a que a complementa
    const bool balcao = nfce || (levou && consumidor_final && contribuinte != "1");
    const wxString destino = da_original ? original["id_municipio"] : ler(outro_local ? "/entrega/municipio/id" : "/destinatario/municipio/id");
    if (!balcao && !destino.empty()) {
        municipio = destino;
        uf_destino = Ler("SELECT uf FROM municipio WHERE id = " + database.Escapar(destino))["uf"];
    }
    interestadual = uf_destino != uf_origem;
    destinatario = !consumidor_final ? "R" : contribuinte == "1" ? "C" : "N";
    // O Simples nao recolhe o Difal nestas vendas (ADI 5464).
    difal = interestadual && consumidor_final && regime == "N" && (contribuinte.empty() || contribuinte == "9");

    Linha aliquota = AliquotaIBSCBS();
    if (aliquota.empty()) {
        Avisar(wxString::Format(L"Não há alíquota do IBS e da CBS para %s, em Cadastros > Fiscal.", DataNaTela(emissao.utf8_string())));
    }
    cobra = aliquota["cobrado"] == "1";

    // NT 2026.005. Antes da cobranca, a empresa do Simples nao precisa informar nada.
    const wxString& opcao = da_empresa["regime_ibs_cbs"];
    if (crt == "4") {
        reforma = Reforma::Nenhuma;
    }
    else if (crt == "3") {
        reforma = opcao == "2" ? Reforma::Simples : opcao == "3" ? Reforma::SimplesSemIBS : Reforma::Regular;
    }
    else {
        reforma = opcao == "1" ? Reforma::Regular : crt == "1" ? Reforma::Simples : Reforma::SimplesSemIBS;
    }
    if (!cobra && reforma != Reforma::Regular) {
        reforma = Reforma::Nenhuma;
    }
}

// ---- O item

void ClassImposto::Calcular(Json& item)
{
    if (!pronta) {
        return;
    }
    item["regime"] = regime.utf8_string();
    if (devolucao) {
        item["grupo_simples"] = "";
        return;
    }
    item["grupo_simples"] = reforma == Reforma::Simples || reforma == Reforma::SimplesSemIBS ? "S" : "";
    const wxString id_produto = Texto(item.at("produto"), "id");
    if (id_produto.empty()) {
        return;
    }

    Conta conta{ item, LerAlterados(item), {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {} };
    conta.alterados.erase(regime == "S" ? "icms.cst" : "icms.csosn"); // a empresa mudou
    for (auto campo = conta.alterados.begin(); campo != conta.alterados.end();) { // apagado, volta a ser calculado
        const std::string grupo = campo->substr(0, campo->find('.')), resto = campo->substr(std::min(grupo.length() + 1, campo->length()));
        const bool vazio = resto.empty() ? Texto(item.at("cfop"), "id").empty() : Grupo{ item.at(grupo), grupo, conta.alterados }.Vazio(resto);
        campo = vazio || (nfce && grupo == "ipi") ? conta.alterados.erase(campo) : std::next(campo);
    }
    PorAlterados(item, conta.alterados);

    conta.produto = Ler("SELECT p.nome, f.id AS id_familia, f.nome AS familia, f.origem FROM produto p "
        "LEFT JOIN familia_tributaria f ON f.id = p.id_familia_tributaria WHERE p.id = " + database.Escapar(id_produto));
    if (conta.produto.empty()) {
        return;
    }
    bool como_na_original = false;
    if (da_original && !conta.Abrir("icms").Vazio(regime == "S" ? "csosn" : "cst")) {
        como_na_original = true;
        for (const char* grupo : GRUPOS) {
            const Grupo aberto = conta.Abrir(grupo);
            for (const auto& campo : aberto.campos.items()) {
                if (!EhValor(campo.key()) && !aberto.Vazio(campo.key())) {
                    conta.alterados.insert(grupo + ("." + campo.key()));
                }
            }
        }
        conta.alterados.erase(regime == "S" ? "icms.cst" : "icms.csosn");
        if (!Texto(item.at("cfop"), "id").empty()) {
            conta.alterados.insert("cfop");
        }
    }
    conta.regra = LerRegra(conta.produto, !como_na_original);
    conta.quantidade = Numero(Texto(item, "quantidade"));
    conta.valor = Numero(Texto(item, "valor_total")) - Numero(Texto(item, "desconto")) + Numero(Texto(item, "frete")) +
        Numero(Texto(item, "seguro")) + Numero(Texto(item, "outras"));

    if (!como_na_original) {
        item["id_regra"] = Inteiro(conta.Regra("id"));
        item["mensagem"] = conta.Regra("mensagem").utf8_string();
    }
    if (!conta.Regra("id_cfop").empty() && conta.alterados.count("cfop") == 0) {
        item["cfop"] = { { "id", Inteiro(conta.Regra("id_cfop")) }, { "codigo", conta.Regra("cfop_codigo").utf8_string() },
            { "descricao", conta.Regra("cfop_descricao").utf8_string() } };
        const wxString codigo = conta.Regra("cfop_codigo");
        if (Um(codigo.Left(1), { "1", "5" }) ? interestadual : Um(codigo.Left(1), { "2", "6" }) && !interestadual) {
            Avisar(wxString::Format(L"A família tributária \"%s\" usa o CFOP %s na regra de %s, e a nota é de %s para %s. Acerte o CFOP da regra.",
                conta.produto.at("familia"), codigo, interestadual ? L"fora do estado" : L"dentro do estado", uf_origem, uf_destino));
        }
    }

    if (cobra && preco_com_ibs_cbs && !Texto(item, "preco_final").empty() && conta.quantidade.Sinal() > 0 && conta.valor.Sinal() > 0) {
        CalcularPorDentro(conta);
    }
    else {
        CalcularPorFora(conta);
    }
}

// O ICMS entra na conta do IBS e da CBS, que o descontam da base, e eles entram na do ICMS: repete ate
// nenhum centavo mudar. A cada volta a diferenca cai para menos de um decimo.
void ClassImposto::CalcularPorFora(Conta& conta)
{
    for (int volta = 0; volta < 20; volta++) {
        CalcularTodos(conta);
        const Decimal por_fora = cobra ? conta.seletivo + (sem_ibs_cbs_no_icms ? Decimal() : conta.ibs_cbs) : Decimal();
        if (por_fora == conta.por_fora) {
            break;
        }
        conta.por_fora = por_fora;
    }
}

// O valor do item, como esta, e o que o cliente paga, fora o IPI, a ST e o Seletivo: procura o valor que,
// somado ao IBS e a CBS dele, da esse. Como cada imposto e arredondado, as vezes nenhum da, e falta ou sobra
// um centavo, que vai para o proprio imposto. A Sefaz aceita essa diferenca (NT 2025.002, UB35, UB54 e UB67).
void ClassImposto::CalcularPorDentro(Conta& conta)
{
    const Decimal pago = conta.valor, centavo = Decimal(1) / 100;
    const Decimal fora_do_produto = conta.valor - Numero(Texto(conta.item, "valor_total")); // frete, desconto e outros
    using Tentativa = std::pair<Decimal, Decimal>; // o valor e o Seletivo
    std::map<Tentativa, Decimal> tentativas; // e quanto faltou
    const auto calcular = [&](const Tentativa& tentativa) {
        conta.valor = tentativa.first;
        conta.por_fora = tentativa.second + (sem_ibs_cbs_no_icms ? Decimal() : pago - conta.valor);
        CalcularTodos(conta);
        return pago - conta.valor - conta.ibs_cbs;
    };
    Tentativa tentativa(pago, 0);
    for (int volta = 0; volta < 40; volta++) {
        const Decimal falta = calcular(tentativa);
        if (!falta.Sinal() && conta.seletivo == tentativa.second) {
            break;
        }
        const bool perto = !(falta > centavo * 3) && !(falta < -centavo * 3);
        if (perto && !tentativas.insert({ tentativa, falta }).second) { // ja passou por aqui: nenhum valor fecha
            const auto sem_sinal = [](const Decimal& numero) { return numero.Sinal() < 0 ? -numero : numero; };
            const auto melhor = std::min_element(tentativas.begin(), tentativas.end(),
                [&](const auto& a, const auto& b) { return sem_sinal(a.second) < sem_sinal(b.second); });
            conta.acerto = melhor->second;
            calcular(melhor->first);
            break;
        }
        tentativa = { conta.valor + (perto ? centavo * falta.Sinal() : falta), conta.seletivo };
    }

    const Decimal total = conta.valor - fora_do_produto;
    if (total.Sinal() <= 0) { // o imposto do frete passa do preco do produto
        Avisar(wxString::Format(L"O preço de \"%s\" é pequeno demais perto do frete e das outras despesas para tirar dele o IBS e a CBS, que foram somados por fora.",
            conta.produto["nome"]));
        conta.valor = pago;
        conta.por_fora = conta.acerto = 0;
        CalcularPorFora(conta);
        return;
    }
    Decimal unitario;
    for (int casas = 2; casas <= 10; casas++) { // as que bastam para dar o mesmo total
        unitario = (total / conta.quantidade).Arredondar(casas);
        if ((unitario * conta.quantidade).Arredondar(2) == total) {
            break;
        }
    }
    conta.item["valor_unitario"] = unitario.Json();
    conta.item["valor_total"] = total.Json();
}

void ClassImposto::CalcularTodos(Conta& conta)
{
    for (const char* grupo : GRUPOS) {
        conta.Abrir(grupo).Limpar();
    }
    CalcularIPI(conta);
    CalcularICMS(conta);
    conta.pis_cofins = 0;
    if (!cobra) { // a CBS toma o lugar deles
        CalcularPisCofins(conta, "PIS");
        CalcularPisCofins(conta, "COFINS");
    }
    conta.seletivo = conta.ibs_cbs = 0;
    if (cobra) {
        CalcularSeletivo(conta);
    }
    CalcularIBSCBS(conta);
}

void ClassImposto::CalcularIPI(Conta& conta)
{
    conta.ipi = 0;
    if (nfce) { // a Sefaz nao aceita o grupo dele
        return;
    }
    Grupo ipi = conta.Abrir("ipi");
    ipi.Por("cst", conta.Regra("cst_ipi"));
    const wxString cst = ipi.Ler("cst");
    if (cst.empty()) {
        return;
    }
    ipi.Por("cEnq", conta.Regra("enq_ipi").empty() ? wxString("999") : conta.Regra("enq_ipi"));
    if (Um(cst, { "00", "49", "50", "99" })) {
        ipi.Por("calculo", wxString("P"));
        if (ipi.Ler("calculo") == "Q") {
            conta.ipi = ipi.PorValor("vIPI", ipi.PorValor("qUnid", conta.quantidade, 4) * ipi.Valor("vUnid"));
        }
        else {
            const Decimal base = ipi.PorValor("vBC", conta.valor);
            conta.ipi = ipi.PorValor("vIPI", base * ipi.PorPercentual("pIPI", Numero(conta.Regra("aliq_ipi"))) / 100);
        }
    }
}

void ClassImposto::CalcularICMS(Conta& conta)
{
    Grupo icms = conta.Abrir("icms");
    icms.Por("origem", conta.produto["origem"]);
    icms.Por("cst", regime == "N" ? conta.Regra("cst_icms") : wxString());
    icms.Por("csosn", regime == "S" ? conta.Regra("csosn") : wxString());
    const wxString cst = icms.Ler(regime == "S" ? "csosn" : "cst");
    conta.icms = conta.fcp = 0;
    if (cst.empty()) {
        return;
    }
    // O IPI so entra na base se o comprador nao for revender nem industrializar (Constituicao, art. 155, par. 2, XI).
    const Decimal base = conta.valor + (consumidor_final ? conta.ipi : Decimal()) + conta.por_fora;
    const auto padrao = [&] { return interestadual ? Interestadual(icms.Ler("origem")) : Numero(AliquotaDoEstado(uf_origem)["aliq_interna"]); };
    const wxString& da_regra = conta.Regra("aliq_icms");
    const Decimal reducao = Numero(conta.Regra("reducao_bc"));

    Decimal proprio, fcp;
    if (Um(cst, { "00", "10", "20", "51", "70", "90" }) || (cst == "900" && (!da_regra.empty() || icms.Alterado("pICMS")))) {
        icms.Por("modBC", conta.Regra("mod_bc").empty() ? wxString("3") : conta.Regra("mod_bc"));
        Decimal menos;
        if (!Um(cst, { "00", "10" }) && (reducao.Sinal() || icms.Alterado("pRedBC"))) {
            menos = icms.PorPercentual("pRedBC", reducao);
            if (Um(cst, { "51", "90" })) {
                icms.Por("cBenefRBC", conta.Regra("cbenef_rbc"));
            }
        }
        const Decimal reduzida = icms.PorValor("vBC", base * (Decimal(100) - menos) / 100);
        const Decimal imposto = reduzida * icms.PorPercentual("pICMS", da_regra.empty() ? padrao() : Numero(da_regra)) / 100;
        const bool diferido = cst == "51" || (cst == "90" && (!conta.Regra("dif_icms").empty() || icms.Alterado("pDif")));
        if (diferido) {
            const Decimal operacao = icms.PorValor("vICMSOp", imposto);
            const Decimal adiado = icms.PorValor("vICMSDif", operacao * icms.PorPercentual("pDif", Numero(conta.Regra("dif_icms"), 100)) / 100);
            proprio = icms.PorValor("vICMS", operacao - adiado);
        }
        else {
            proprio = icms.PorValor("vICMS", imposto);
        }
        // Entre estados, o FCP e o do destino, e vai com o Difal.
        const Decimal aliquota = interestadual ? Decimal() :
            Numero(conta.Regra("aliq_fcp").empty() ? AliquotaDoEstado(uf_origem)["aliq_fcp"] : conta.Regra("aliq_fcp"));
        if (regime == "N" && (aliquota.Sinal() || icms.Alterado("pFCP"))) {
            const Decimal base_fcp = cst == "00" ? reduzida : icms.PorValor("vBCFCP", reduzida);
            fcp = icms.PorValor("vFCP", base_fcp * icms.PorPercentual("pFCP", aliquota) / 100);
            if (diferido) {
                const Decimal adiado = icms.PorValor("vFCPDif", fcp * icms.PorPercentual("pFCPDif", icms.Valor("pDif")) / 100);
                fcp = icms.PorValor("vFCPEfet", fcp - adiado);
            }
        }
    }
    conta.icms = proprio + fcp;
    conta.fcp = fcp;

    if (Um(cst, { "101", "201" })) {
        const Grupo do_simples = conta.Abrir("reforma");
        const wxString atividade = do_simples.Alterado("cAtivSN") ? do_simples.Ler("cAtivSN") : conta.Regra("ativ_sn");
        const Decimal credito = icms.PorPercentual("pCredSN", Numero(DoSimples(atividade)["aliq_cred_icms"]));
        icms.PorValor("vCredICMSSN", base * credito / 100);
    }
    // O ICMS que a ST desconta: o do Simples e o da operacao isenta contam como se fossem cobrados.
    const Decimal cheio = base * (icms.Vazio("pICMS") ? (da_regra.empty() ? padrao() : Numero(da_regra)) : icms.Valor("pICMS")) / 100;
    CalcularST(conta, icms, Um(cst, { "30", "201", "202", "203" }) ? cheio.Arredondar(2) : proprio);

    const wxString& motivo = conta.Regra("mot_deson");
    if (Um(cst, { "20", "30", "40", "41", "50", "70", "90" }) && (!motivo.empty() || icms.Alterado("motDesICMS"))) {
        const Decimal parte = Um(cst, { "20", "70", "90" }) ? icms.Valor("pRedBC") : Decimal(100);
        if (parte.Sinal()) {
            icms.Por("motDesICMS", motivo);
            icms.Por("indDeduzDeson", wxString(conta.Regra("deduz_deson") == "1" ? "1" : "0"));
            // Se ele e descontado do total, o preco ainda esta com o ICMS dentro. Se nao, o preco ja esta sem
            // ele, e a conta e a do imposto que faria parte do preco.
            const Decimal retirado = cheio * parte / 100;
            const Decimal aliquota = base.Sinal() ? cheio * 100 / base : Decimal();
            const bool deduz = icms.Ler("indDeduzDeson") == "1" || !(aliquota < 100);
            icms.PorValor("vICMSDeson", deduz ? retirado : retirado * 100 / (Decimal(100) - aliquota));
        }
    }

    if (Um(cst, { "60", "500" })) { // o que foi retido esta na nota da compra, e e digitado
        const auto por = [&](const char* campo, const wxString& valor) {
            if (!valor.empty()) {
                icms.PorPercentual(campo, Numero(valor));
            }
        };
        por("pST", conta.Regra("aliq_st_retido"));
        por("pFCPSTRet", conta.Regra("aliq_fcp_st_retido"));
        if (consumidor_final && !interestadual) { // o ICMS que haveria sem a ST
            const Decimal menos = icms.PorPercentual("pRedBCEfet", reducao);
            const Decimal efetiva = icms.PorValor("vBCEfet", base * (Decimal(100) - menos) / 100);
            icms.PorValor("vICMSEfet", efetiva * icms.PorPercentual("pICMSEfet", da_regra.empty() ? padrao() : Numero(da_regra)) / 100);
        }
    }

    // Combustiveis: a quantidade e o valor por unidade sao digitados.
    if (Um(cst, { "02", "15", "53" }) && !icms.Vazio("adRemICMS")) {
        const Decimal imposto = icms.PorValor("qBCMono", conta.quantidade, 4) * icms.Valor("adRemICMS");
        if (cst == "53") {
            const Decimal operacao = icms.PorValor("vICMSMonoOp", imposto);
            const Decimal adiado = icms.PorValor("vICMSMonoDif", operacao * icms.PorPercentual("pDif", Numero(conta.Regra("dif_icms"), 100)) / 100);
            conta.icms += icms.PorValor("vICMSMono", operacao - adiado);
        }
        else {
            conta.icms += icms.PorValor("vICMSMono", imposto);
        }
        if (cst == "15" && !icms.Vazio("adRemICMSReten")) {
            icms.PorValor("vICMSMonoReten", icms.PorValor("qBCMonoReten", conta.quantidade, 4) * icms.Valor("adRemICMSReten"));
        }
    }
    if (cst == "61" && !icms.Vazio("adRemICMSRet")) {
        icms.PorValor("vICMSMonoRet", icms.PorValor("qBCMonoRet", conta.quantidade, 4) * icms.Valor("adRemICMSRet"));
    }

    icms.Por("cBenef", conta.Regra("cbenef"));
    icms.Por("cCredPresumido", conta.Regra("ccred_presumido"));
    if (!icms.Vazio("cCredPresumido")) {
        icms.PorValor("vCredPresumido", icms.Valor("vBC") * icms.PorPercentual("pCredPresumido", Numero(conta.Regra("aliq_cred_presumido"))) / 100);
    }
    CalcularDifal(conta, icms, cst);
}

void ClassImposto::CalcularST(Conta& conta, Grupo& icms, const Decimal& proprio)
{
    const wxString cst = icms.Ler(regime == "S" ? "csosn" : "cst");
    const bool outras = Um(cst, { "90", "900" }) && (!conta.Regra("mva").empty() || !conta.Regra("pauta_st").empty() ||
        !conta.Regra("aliq_icms_st").empty() || icms.Alterado("pMVAST") || icms.Alterado("vBCST"));
    if (!outras && !Um(cst, { "10", "30", "70", "201", "202", "203" })) {
        return;
    }
    icms.Por("modBCST", conta.Regra("mod_bc_st").empty() ? wxString("4") : conta.Regra("mod_bc_st"));
    const wxString modo = icms.Ler("modBCST");
    Decimal base = conta.valor + conta.ipi + conta.por_fora;
    if (modo == "4") {
        if (conta.Regra("mva").empty() && !icms.Alterado("pMVAST")) {
            Avisar(wxString::Format(L"A regra de ST de \"%s\" está sem a MVA.", conta.produto["nome"]));
        }
        base = base * (Decimal(100) + icms.PorPercentual("pMVAST", Numero(conta.Regra("mva")))) / 100;
    }
    else if (modo != "6") { // pauta e precos tabelados
        base = conta.quantidade * Numero(conta.Regra("pauta_st"));
    }
    if (!conta.Regra("reducao_bc_st").empty() || icms.Alterado("pRedBCST")) {
        base = base * (Decimal(100) - icms.PorPercentual("pRedBCST", Numero(conta.Regra("reducao_bc_st")))) / 100;
    }
    base = icms.PorValor("vBCST", base);
    Linha do_estado = AliquotaDoEstado(uf_destino);
    const Decimal aliquota = icms.PorPercentual("pICMSST",
        Numero(conta.Regra("aliq_icms_st").empty() ? do_estado["aliq_interna"] : conta.Regra("aliq_icms_st")));
    icms.PorValor("vICMSST", NaoNegativo(base * aliquota / 100 - proprio));
    const Decimal fcp = Numero(conta.Regra("aliq_fcp_st").empty() ? do_estado["aliq_fcp"] : conta.Regra("aliq_fcp_st"));
    if (fcp.Sinal() || icms.Alterado("pFCPST")) {
        const Decimal base_fcp = icms.PorValor("vBCFCPST", base);
        icms.PorValor("vFCPST", NaoNegativo(base_fcp * icms.PorPercentual("pFCPST", fcp) / 100 - icms.Valor("vFCP")));
    }
}

// A diferenca para o estado do consumidor, com a base unica da LC 190/2022.
void ClassImposto::CalcularDifal(Conta& conta, Grupo& icms, const wxString& cst)
{
    icms.Por("difal", Json(difal && Um(cst, { "00", "10", "20", "51", "60", "70", "90" })));
    if (icms.campos.at("difal") != true) {
        return;
    }
    Linha do_estado = AliquotaDoEstado(uf_destino);
    const Decimal base = icms.PorValor("vBCUFDest", conta.valor + conta.ipi + conta.por_fora);
    const Decimal destino = icms.PorPercentual("pICMSUFDest",
        Numero(conta.Regra("aliq_icms_destino").empty() ? do_estado["aliq_interna"] : conta.Regra("aliq_icms_destino")));
    icms.Por("pICMSInter", wxString::Format("%d.00", static_cast<int>(Interestadual(icms.Ler("origem")).Double())));
    const Decimal parte = icms.PorPercentual("pICMSInterPart", 100);
    const Decimal diferenca = base * NaoNegativo(destino - icms.Valor("pICMSInter")) / 100;
    conta.icms += icms.PorValor("vICMSUFDest", diferenca * parte / 100);
    conta.icms += icms.PorValor("vICMSUFRemet", diferenca * (Decimal(100) - parte) / 100);
    const Decimal fcp = Numero(conta.Regra("aliq_fcp").empty() ? do_estado["aliq_fcp"] : conta.Regra("aliq_fcp"));
    if (fcp.Sinal() || icms.Alterado("pFCPUFDest")) {
        const Decimal base_fcp = icms.PorValor("vBCFCPUFDest", base);
        conta.fcp = icms.PorValor("vFCPUFDest", base_fcp * icms.PorPercentual("pFCPUFDest", fcp) / 100);
        conta.icms += conta.fcp;
    }
}

// O ICMS nao faz parte da base (Lei 14.592/2023), nem o Difal (Parecer SEI 71/2025 da PGFN). O FCP faz, para
// a Receita Federal (Solucao de Consulta Cosit 61/2024).
void ClassImposto::CalcularPisCofins(Conta& conta, const std::string& nome)
{
    const bool pis = nome == "PIS";
    Grupo grupo = conta.Abrir(pis ? "pis" : "cofins");
    const wxString& da_regra = conta.Regra(pis ? "aliq_pis" : "aliq_cofins");
    grupo.Por("cst", conta.Regra(pis ? "cst_pis" : "cst_cofins"));
    const wxString cst = grupo.Ler("cst");
    if (cst.empty() || Um(cst, { "04", "05", "06", "07", "08", "09" })) {
        return;
    }
    const bool basico = Um(cst, { "01", "02" });
    if (!basico && cst != "03") {
        grupo.Por("calculo", wxString("P"));
    }
    if (cst == "03" || grupo.Ler("calculo") == "Q") {
        conta.pis_cofins += grupo.PorValor("v" + nome, grupo.PorValor("qBCProd", conta.quantidade, 4) * grupo.Valor("vAliqProd"));
        return;
    }
    const Decimal aliquota = grupo.PorPercentual("p" + nome, Numero(da_regra));
    const Decimal base = grupo.PorValor("vBC", basico || aliquota.Sinal() ? NaoNegativo(conta.valor - conta.icms + conta.fcp) : Decimal());
    conta.pis_cofins += grupo.PorValor("v" + nome, base * aliquota / 100);
}

static Json LookupDaRegra(const wxString& id, const wxString& codigo, const wxString& descricao)
{
    return { { "id", Inteiro(id) }, { "codigo", codigo.utf8_string() }, { "descricao", descricao.utf8_string() } };
}

// LC 214/2025, art. 417: sem o ICMS, o IBS, a CBS e ele mesmo.
void ClassImposto::CalcularSeletivo(Conta& conta)
{
    Grupo grupo = conta.Abrir("reforma");
    if (!conta.Regra("id_cclasstrib_is").empty()) {
        grupo.Por("cclasstrib_is", LookupDaRegra(conta.Regra("id_cclasstrib_is"), conta.Regra("cclasstrib_is_codigo"),
            conta.Regra("cclasstrib_is_descricao")));
    }
    const wxString classe = grupo.Ler("cclasstrib_is");
    if (!classe.StartsWith("000") && !classe.StartsWith("200")) {
        return; // nao tem, ou ja foi pago
    }
    const wxString& percentual = conta.Regra("aliq_is");
    const wxString& por_unidade = conta.Regra("valor_is");
    if (percentual.empty() && por_unidade.empty() && !grupo.Alterado("pIS") && !grupo.Alterado("adRemIS") && !grupo.Alterado("vIS")) {
        Avisar(wxString::Format(L"A regra de \"%s\" tem o Imposto Seletivo, mas está sem a alíquota dele.", conta.produto["nome"]));
    }
    const Decimal base = grupo.PorValor("vBCIS", NaoNegativo(conta.valor - conta.icms));
    Decimal imposto = base * grupo.PorPercentual("pIS", Numero(percentual)) / 100;
    if (!por_unidade.empty() || grupo.Alterado("adRemIS")) {
        grupo.Por("uTribIS", Texto(conta.item, "unidade"));
        const Decimal valor = grupo.PorPercentual("adRemIS", Numero(por_unidade));
        imposto = imposto + valor * grupo.PorValor("qTribIS", conta.quantidade, 4);
    }
    conta.seletivo = grupo.PorValor("vIS", imposto);
}

void ClassImposto::CalcularIBSCBS(Conta& conta)
{
    if (reforma == Reforma::Nenhuma) {
        return;
    }
    Grupo grupo = conta.Abrir("reforma");
    for (const char* campo : { "cclasstrib", "cclasstrib_reg" }) {
        const wxString& id = conta.Regra(std::string("id_") + campo);
        if (!id.empty()) {
            grupo.Por(campo, LookupDaRegra(id, conta.Regra(std::string(campo) + "_codigo"), conta.Regra(std::string(campo) + "_descricao")));
        }
    }
    const wxString codigo = grupo.Ler("cclasstrib");
    if (codigo.empty()) {
        if (!conta.regra.empty() && !conta.Regra("id").empty()) {
            Avisar(wxString::Format(L"A regra de \"%s\" está sem a classificação do IBS e da CBS.", conta.produto["nome"]));
        }
        return;
    }
    const wxString cst = codigo.Left(3);
    if (!Um(cst, { "000", "010", "011", "200", "220", "221", "222", "510", "515", "550", "830" })) {
        return; // isento, imune, monofasico e outros, que nao tem conta aqui
    }

    if (reforma != Reforma::Regular) { // o que esta dentro do Simples nao e somado ao preco
        grupo.Por("cAtivSN", conta.Regra("ativ_sn"));
        Linha percentuais = DoSimples(grupo.Ler("cAtivSN"));
        if (reforma == Reforma::Simples) {
            grupo.PorValor("vIBSSN", conta.valor * grupo.PorPercentual("pIBSSN", Numero(percentuais["aliq_ibs"])) / 100);
        }
        grupo.PorValor("vCBSSN", conta.valor * grupo.PorPercentual("pCBSSN", Numero(percentuais["aliq_cbs"])) / 100);
        if (reforma == Reforma::Simples) {
            return;
        }
    }

    const auto classe = [&](const wxString& qual) {
        return Ler("SELECT red_ibs, red_cbs, exige_regular FROM cclasstrib WHERE codigo = " + database.Escapar(qual) +
            " ORDER BY u_delete IS NOT NULL, id LIMIT 1");
    };
    Linha principal = classe(codigo);
    const wxString regular = grupo.Ler("cclasstrib_reg");
    Linha da_regular = regular.empty() ? Linha() : classe(regular);
    if (regular.empty() && principal["exige_regular"] == "1") {
        Avisar(wxString::Format(L"A classificação %s, de \"%s\", pede também a da tributação regular.", codigo, conta.produto["nome"]));
    }

    Linha aliquota = AliquotaIBSCBS();
    // LC 214/2025, art. 12: sem o ICMS, o PIS, a Cofins e o IPI, com o Seletivo.
    const Decimal base = grupo.PorValor("vBC", NaoNegativo(conta.valor + conta.seletivo - conta.icms - conta.pis_cofins));
    std::vector<std::pair<std::string, Decimal>> restos; // o que cada imposto perdeu ao arredondar
    struct Parte { const char* nome; const char* aliquota; const char* reducao; };
    for (const Parte& parte : { Parte{ "IBSUF", "aliq_ibs_uf", "red_ibs" }, Parte{ "IBSMun", "aliq_ibs_mun", "red_ibs" }, Parte{ "CBS", "aliq_cbs", "red_cbs" } }) {
        const std::string nome = parte.nome;
        const bool no_simples = reforma == Reforma::SimplesSemIBS && nome == "CBS"; // vai no grupo do Simples
        const Decimal cheia = no_simples ? Decimal() : Numero(aliquota[parte.aliquota]);
        Decimal efetiva = grupo.PorPercentual("p" + nome, cst == "550" ? Decimal() : cheia); // suspenso
        if (Um(cst, { "011", "200", "515" })) {
            const Decimal reducao = grupo.PorPercentual("pRedAliq" + nome, Numero(principal[parte.reducao]));
            efetiva = grupo.PorPercentual("pAliqEfet" + nome, efetiva * (Decimal(100) - reducao) / 100);
        }
        const Decimal exato = base * efetiva / 100;
        Decimal imposto = exato.Arredondar(2);
        if (Um(cst, { "510", "515" })) {
            imposto = imposto - grupo.PorValor("vDif" + nome, imposto * grupo.PorPercentual("pDif" + nome, 100) / 100);
        }
        else if (exato.Sinal() && !grupo.Alterado("v" + nome)) {
            restos.push_back({ nome, exato - imposto });
        }
        conta.ibs_cbs += grupo.PorValor("v" + nome, imposto);
        if (!regular.empty()) {
            const Decimal sem_beneficio = grupo.PorPercentual("pAliqEfetReg" + nome, cheia * (Decimal(100) - Numero(da_regular[parte.reducao])) / 100);
            grupo.PorValor("vTribReg" + nome, base * sem_beneficio / 100);
        }
    }
    // Os centavos do acerto vao, um para cada, para os que estavam mais perto de arredondar para o outro lado.
    const int sinal = conta.acerto.Sinal();
    const Decimal centavo = Decimal(sinal) / 100;
    std::sort(restos.begin(), restos.end(), [&](const auto& a, const auto& b) { return a.second * sinal > b.second * sinal; });
    Decimal falta = conta.acerto;
    for (size_t i = 0; i < restos.size() && falta.Sinal(); i++, falta = falta - centavo) {
        const std::string campo = "v" + restos[i].first;
        grupo.PorValor(campo, grupo.Valor(campo) + centavo);
        conta.ibs_cbs += centavo;
    }
}
