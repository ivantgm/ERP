#include "ClassNotaDevolucao.h"
#include "ClassCompra.h"
#include "ClassException.h"
#include "ClassImportadorCompra.h"
#include "ClassManifesto.h"
#include "ClassNotaFiscal.h"
#include "Util.h"
#include "Vigencia.h"
#include <map>
#include <memory>
#include <tuple>

using Json = ClassNotaDevolucao::Json;
using Caminho = Json::json_pointer;
using LeitorNFe::Grupo;

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

static wxString Dinheiro(const Decimal& valor)
{
    return "R$ " + FormatarNumero(valor.Texto(2), 2);
}

ClassNotaDevolucao::Ligada ClassNotaDevolucao::Procurar(const wxString& nota) const
{
    const DataSet dados = database.Execute("SELECT id, situacao FROM devolucao_compra WHERE u_delete IS NULL AND id_nota_fiscal = " + database.Escapar(nota) + " ORDER BY id DESC LIMIT 1");
    return dados.linhas.empty() ? Ligada() : Ligada{ dados.linhas[0][0], dados.linhas[0][1] };
}

// ---- Gerar

// O XML da compra, com as conferencias que so dependem dele.
struct NotaDeOrigem
{
    const LeitorNFe::Nota xml;
    wxString chave, numero;
    bool digitada = false; // a compra, e nao veio deste XML
    std::map<wxString, size_t> itens; // entao, o item do XML de cada um da compra

    NotaDeOrigem(const std::string& texto, const wxString& chave, const wxString& numero) : xml(texto), chave(chave), numero(numero) {}

    // A posicao na compra e a do item no XML. Se a compra foi mexida, vale o codigo do fornecedor, se for de um item so.
    Grupo Item(const wxString& id, size_t posicao, const wxString& codigo) const
    {
        if (digitada) {
            const auto item = itens.find(id);
            return item == itens.end() ? Grupo() : xml.dets.at(item->second);
        }
        const auto mesmo = [&](const Grupo& det) { return codigo.empty() || det.Texto("prod/cProd").Strip(wxString::both) == codigo; };
        if (posicao > 0 && posicao <= xml.dets.size() && mesmo(xml.dets[posicao - 1])) {
            return xml.dets[posicao - 1];
        }
        Grupo achado;
        for (const Grupo& det : xml.dets) {
            if (!codigo.empty() && mesmo(det)) {
                if (achado.Existe()) {
                    return Grupo();
                }
                achado = det;
            }
        }
        return achado;
    }
};

static void ConferirModelo(const wxString& compra, const wxString& modelo)
{
    if (modelo != "55") {
        throw ERPException(wxString::Format(L"A compra %s não entrou com uma NF-e, e o ERP não gera a nota de devolução dela. Efetive a devolução sem a nota, e confirme com o contador o documento "
            L"que acompanha a mercadoria.", compra));
    }
}

static std::unique_ptr<NotaDeOrigem> LerOrigem(ClassDatabase& database, const wxString& compra)
{
    const DataSet dados = database.Execute("SELECT c.modelo, c.numero, c.chave, HEX(COALESCE(c.xml, c.xml_devolucao)), p.cpf_cnpj, p.nome, CASE WHEN c.xml IS NULL THEN 1 ELSE 0 END "
        "FROM compra c JOIN pessoa p ON p.id = c.id_fornecedor WHERE c.id = " + database.Escapar(compra));
    const std::vector<wxString>& linha = dados.linhas.at(0);
    ConferirModelo(compra, linha[0]);
    if (linha[3].empty()) {
        throw ERPException(wxString::Format(L"A compra %s foi digitada à mão, sem o XML da nota %s, e é dele que vêm os impostos da nota de devolução. Clique em Gerar nota de novo, e escolha o "
            L"arquivo.", compra, linha[1]));
    }
    const std::string texto = DeHexadecimal(linha[3]);
    auto origem = std::make_unique<NotaDeOrigem>(texto, linha[2], linha[1]);
    origem->digitada = linha[6] == "1";
    if (origem->digitada) { // a compra pode ter sido estornada e mudada depois
        origem->itens = ClassImportadorCompra(database, texto).LigarItens(compra);
    }
    const wxString finalidade = origem->xml.ide.Texto("finNFe");
    if (finalidade != "1" && finalidade != "2" && finalidade != "3") {
        throw ERPException(wxString::Format(L"A nota %s já é uma nota de devolução, de crédito ou de débito, e não pode ser devolvida com outra nota de devolução.", linha[1]));
    }
    const wxString emitente = origem->xml.emit.Tem("CNPJ") ? origem->xml.emit.Texto("CNPJ") : origem->xml.emit.Texto("CPF");
    if (emitente.Upper() != linha[4].Upper()) {
        throw ERPException(wxString::Format(L"A nota %s foi emitida por outro CNPJ, e não pelo fornecedor da compra, %s. A nota de devolução precisa ir para quem emitiu a original.", linha[1], linha[5]));
    }
    if (!ClassNotaFiscal::ChaveValida(linha[2])) {
        throw ERPException(wxString::Format(L"A chave de acesso da nota %s, na compra %s, não está certa.", linha[1], compra));
    }
    const ClassManifesto::DaCompra na_sefaz = ClassManifesto::LerDaCompra(database, compra);
    if (na_sefaz.cancelada) {
        throw ERPException(wxString::Format(L"O fornecedor cancelou a nota %s, e a Sefaz não aceita devolver uma nota cancelada.", linha[1]));
    }
    return origem;
}

std::vector<ClassNotaDevolucao::Falta> ClassNotaDevolucao::FaltaXML(const wxString& devolucao)
{
    std::vector<Falta> faltam;
    const DataSet compras = database.Execute("SELECT c.id, c.modelo, c.numero, p.nome, HEX(c.xml_devolucao), HEX((SELECT m.xml FROM manifesto m WHERE m.u_delete IS NULL AND m.tem_xml = 1 AND "
        "m.chave = c.chave AND m.id_empresa = c.id_empresa ORDER BY m.id LIMIT 1)), CASE WHEN c.xml IS NULL THEN 1 ELSE 0 END FROM compra c JOIN pessoa p ON p.id = c.id_fornecedor "
        "WHERE c.id IN (SELECT i.id_compra FROM compra_item i JOIN devolucao_compra_item d ON d.id_compra_item = i.id WHERE d.u_delete IS NULL AND d.id_devolucao_compra = " +
        database.Escapar(devolucao) + ") ORDER BY c.id");
    for (const auto& compra : compras.linhas) { // antes de pedir qualquer arquivo
        ConferirModelo(compra[0], compra[1]);
    }
    for (const auto& compra : compras.linhas) {
        if (compra[6] != "1") {
            continue;
        }
        if (!compra[4].empty()) {
            try {
                ClassImportadorCompra(database, DeHexadecimal(compra[4])).LigarItens(compra[0]);
                continue;
            }
            catch (const ERPException&) { // a compra mudou depois: pode ser a de outra nota
            }
        }
        if (!compra[5].empty()) {
            GuardarXML(compra[0], DeHexadecimal(compra[5]));
            continue;
        }
        faltam.push_back({ compra[0], compra[2], compra[3] });
    }
    return faltam;
}

void ClassNotaDevolucao::GuardarXML(const wxString& compra, const std::string& xml)
{
    const ClassImportadorCompra nota(database, xml);
    nota.LigarItens(compra);
    nota.GravarXMLDevolucao(compra);
}

wxString ClassNotaDevolucao::CFOP(const wxString& produto, bool com_st, bool mesmo_estado, bool mei) const
{
    const DataSet tipo = database.Execute("SELECT tipo FROM produto WHERE id = " + database.Escapar(produto));
    const bool insumo = !tipo.linhas.empty() && tipo.linhas[0][0] == "I";
    const wxString codigo = wxString(mesmo_estado ? "5" : "6") + (mei ? "202" : insumo ? (com_st ? "410" : "201") : com_st ? "411" : "202");
    const DataSet dados = database.Execute("SELECT id FROM cfop WHERE u_delete IS NULL AND codigo = " + database.Escapar(codigo) + " ORDER BY id LIMIT 1");
    if (dados.linhas.empty()) {
        throw ERPException(wxString::Format(L"O CFOP %s, da devolução de compra, não está cadastrado. Inclua em Cadastros > Fiscal > CFOP.", codigo));
    }
    return dados.linhas[0][0];
}

// A quantidade em embalagens do fornecedor, se for um numero inteiro delas. Com o fator 1, as unidades sao a mesma.
static bool EmEmbalagens(const Decimal& quantidade, const Decimal& fator, Decimal& embalagens)
{
    embalagens = fator == 1 ? quantidade : (quantidade / fator).Arredondar(0);
    return embalagens * fator == quantidade;
}

static wxString Juntar(const wxString& antes, const wxString& texto)
{
    return antes + (antes.empty() || texto.empty() ? "" : " ") + texto;
}

Json ClassNotaDevolucao::Montar(ClassCadastro& cadastro, ClassDevolucaoCompra& regras, const Json& devolucao) const
{
    const wxString empresa = Texto(devolucao, "/empresa/id"), fornecedor = Texto(devolucao, "/fornecedor/id");
    const DataSet da_empresa = database.Execute("SELECT crt, compra_ipi, devolucao_st FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    const wxString crt = da_empresa.linhas.at(0)[0];
    ClassNotaFiscal calculo(database);
    ClassImpostoDevolvido::Empresa opcoes;
    opcoes.simples = calculo.Regime(empresa) == "S";
    opcoes.ipi_devolvido = da_empresa.linhas[0][1] != "0";
    opcoes.st_no_campo = da_empresa.linhas[0][2] == "S";
    const auto estado = [&](const wxString& pessoa, const wxString& quem) {
        const DataSet dados = database.Execute("SELECT m.uf FROM pessoa_endereco e JOIN municipio m ON m.id = e.id_municipio WHERE e.u_delete IS NULL AND e.id_pessoa = " +
            database.Escapar(pessoa) + " ORDER BY e.padrao DESC, e.id LIMIT 1");
        if (dados.linhas.empty() || dados.linhas[0][0].empty()) {
            throw ERPException(quem + L" está sem o município no endereço, e o CFOP depende do estado. Preencha no cadastro.");
        }
        return dados.linhas[0][0];
    };
    opcoes.mesmo_estado = estado(empresa, "A empresa") == estado(fornecedor, "O fornecedor");

    const DataSet natureza = database.Execute("SELECT id FROM natureza_operacao WHERE u_delete IS NULL AND ativo = 1 AND finalidade = 4 AND entrada_saida = 'S' AND tipo = 'C' ORDER BY id LIMIT 1");
    if (natureza.linhas.empty()) {
        throw ERPException(L"Falta uma natureza da operação de devolução de compra. Inclua em Cadastros > Fiscal > Naturezas de operação, de saída, com o tipo Compra e a finalidade Devolução.");
    }
    Json nota = cadastro.Novo();
    const Json& campos = cadastro.Estrutura().at("campos");
    const Json& do_item = campos.at("itens").at("campos");
    cadastro.PorColuna(nota, { "id_natureza", natureza.linhas[0][0] });
    cadastro.PorColuna(nota, { "id_empresa", empresa });
    cadastro.PorColuna(nota, { "id_pessoa", fornecedor });
    nota["id_devolucao"] = devolucao.at("id");
    nota["modelo"] = "55";
    for (const auto& valor : calculo.DaPessoa(fornecedor)) {
        nota[valor.first] = valor.first == Caminho("/destinatario/municipio") ?
            cadastro.LerLookup(campos.at("destinatario").at("campos").at("municipio"), TextoDoJson(valor.second)) : valor.second;
    }
    nota["consumidor_final"] = false;
    nota["presenca"] = "0"; // nao se aplica
    nota["transporte"]["mod_frete"] = "9"; // sem frete, ate a pessoa dizer outro

    std::map<wxString, std::unique_ptr<NotaDeOrigem>> origens; // pela compra
    for (const wxString& compra : regras.Compras(devolucao)) {
        origens[compra] = LerOrigem(database, compra);
    }
    const ClassImpostoDevolvido impostos(database, cadastro, opcoes);
    ClassImpostoDevolvido::Resumo soma;
    std::vector<const Json*> ordem;
    for (const Json& item : devolucao.at("itens")) {
        ordem.push_back(&item);
    }
    std::stable_sort(ordem.begin(), ordem.end(), [&](const Json* um, const Json* outro) {
        const auto &a = regras.Procurar(*um), &b = regras.Procurar(*outro);
        return std::make_tuple(a.compra.length(), a.compra, a.posicao) < std::make_tuple(b.compra.length(), b.compra, b.posicao);
    });
    std::map<wxString, Json> outras; // as notas das outras devolucoes, pelo codigo
    for (const Json* devolvido : ordem) {
        const ClassDevolucaoCompra::Origem& origem = regras.Procurar(*devolvido);
        const wxString nome = "\"" + Texto(*devolvido, "/produto/nome") + "\"";
        const Decimal quantidade = Numero(*devolvido, "/quantidade");
        if (origem.devolvida + quantidade > origem.quantidade) {
            throw ERPException(wxString::Format(L"%s: a quantidade devolvida passa da que está na nota do fornecedor, porque entrou mais do que ele faturou. A nota de devolução só pode ter o que está "
                L"na nota: devolva o resto em outra devolução, sem nota.", nome));
        }
        const std::vector<wxString> da_compra = database.Execute("SELECT codigo_fornecedor, fator, desconto FROM compra_item WHERE id = " + database.Escapar(origem.id)).linhas.at(0);
        const NotaDeOrigem& original = *origens.at(origem.compra);
        const wxString codigo = wxString(da_compra[0]).Strip(wxString::both);
        const Grupo det = original.Item(origem.id, static_cast<size_t>(std::max(origem.posicao, 0L)), codigo), prod = det.Abrir("prod");
        if (!det.Existe()) {
            throw ERPException(wxString::Format(L"%s não foi encontrado no XML da nota %s.", nome, original.numero));
        }

        Json item = cadastro.NovoItem(Caminho("/itens"));
        item["id_devolucao_item"] = devolvido->at("id");
        item["posicao"] = nota.at("itens").size() + 1;
        item["produto"] = cadastro.LerLookup(do_item.at("produto"), origem.produto);
        item["descricao"] = prod.Texto("xProd").Left(120).utf8_string();
        item["ncm"] = prod.Texto("NCM").utf8_string();
        item["cest"] = prod.Texto("CEST").utf8_string();
        item["ref_chave"] = original.chave.utf8_string();
        long numero = 0;
        det.Atributo("nItem").ToLong(&numero);
        item["ref_item"] = numero;
        item["compoe_total"] = true;

        // Na unidade do fornecedor, se der embalagens inteiras, tambem em cada lote.
        Decimal fator, na_nota;
        Decimal::Ler(da_compra[1], fator);
        if (original.digitada && prod.Numero("qCom").Sinal() > 0) { // a pessoa pode ter digitado em outra unidade
            fator = origem.quantidade / prod.Numero("qCom");
        }
        bool embalagem = fator.Sinal() > 0 && EmEmbalagens(quantidade, fator, na_nota);
        for (const Json& lote : devolvido->at("lotes")) {
            Decimal parte;
            embalagem = embalagem && EmEmbalagens(Numero(lote, "/quantidade"), fator, parte);
        }
        if (!embalagem) {
            na_nota = quantidade;
        }
        for (const Json& lote : devolvido->at("lotes")) {
            Decimal parte = Numero(lote, "/quantidade");
            if (embalagem) {
                EmEmbalagens(Decimal(parte), fator, parte);
            }
            item["lotes"].push_back({ { "lote", cadastro.LerLookup(do_item.at("lotes").at("campos").at("lote"), Texto(lote, "/id_lote")) }, { "quantidade", parte.Json() } });
        }
        const wxString unidade = Texto(*devolvido, "/produto/un");
        const bool tributavel = !embalagem && prod.Texto("uTrib").Upper() == unidade.Upper();
        item["unidade"] = (embalagem ? prod.Texto("uCom") : unidade).Left(6).utf8_string();
        const wxString gtin = embalagem ? prod.Texto("cEAN") : tributavel ? prod.Texto("cEANTrib") : wxString();
        item["gtin"] = (gtin.IsNumber() ? gtin : wxString()).utf8_string();
        item["quantidade"] = na_nota.Json();
        const Decimal total = Numero(*devolvido, "/valor_total");
        item["valor_total"] = total.Json();
        item["valor_unitario"] = (total / na_nota).Arredondar(10).Json();
        for (const char* campo : { "desconto", "frete", "seguro", "outras" }) {
            item[campo] = devolvido->at(campo);
        }

        ClassImpostoDevolvido::Parte parte;
        parte.quantidade = origem.quantidade;
        parte.antes = origem.devolvida;
        parte.agora = quantidade;
        const Decimal desonerado = det.Numero("imposto/ICMS/*/vICMSDeson");
        parte.deduz_desoneracao = desonerado.Sinal() > 0 && !(origem.Desconto() < prod.Numero("vDesc") + desonerado);
        parte.v_ipi = Numero(*devolvido, "/v_ipi");
        parte.v_st = Numero(*devolvido, "/v_st");
        parte.v_fcp_st = Numero(*devolvido, "/v_fcp_st");
        parte.v_ibs = Numero(*devolvido, "/v_ibs");
        parte.v_cbs = Numero(*devolvido, "/v_cbs");
        parte.v_is = Numero(*devolvido, "/v_is");
        parte.cobrado = original.xml.por_fora;
        for (const auto& linha : database.Execute("SELECT d.id, v.id_nota_fiscal FROM devolucao_compra_item d JOIN devolucao_compra v ON v.id = d.id_devolucao_compra WHERE d.u_delete IS NULL "
                "AND v.u_delete IS NULL AND v.situacao NOT IN ('D', 'C') AND d.id_compra_item = " + database.Escapar(origem.id) + " AND v.id <> " +
                database.Escapar(Texto(devolucao, "/id"))).linhas) {
            if (linha[1].empty()) { // efetivada sem a nota
                parte.outras.clear();
                break;
            }
            if (outras.count(linha[1]) == 0) {
                outras[linha[1]] = cadastro.Ler(linha[1]);
            }
            for (const Json& outro : outras.at(linha[1]).at("itens")) {
                if (Texto(outro, "/id_devolucao_item") == linha[0]) {
                    parte.outras.push_back(outro);
                }
            }
        }
        const ClassImpostoDevolvido::Resumo resumo = impostos.Copiar(det, parte, item);
        item["cfop"] = cadastro.LerLookup(do_item.at("cfop"), CFOP(origem.produto, resumo.com_st, opcoes.mesmo_estado, crt == "4"));

        wxString info = codigo.empty() ? wxString() : wxString::Format(L"Código do fornecedor: %s.", codigo);
        if (resumo.v_st.Sinal() > 0) {
            info = Juntar(info, wxString::Format(L"ICMS ST da nota de origem: base %s, valor %s.", Dinheiro(resumo.base_st), Dinheiro(resumo.v_st)));
        }
        if (resumo.v_fcp_st.Sinal() > 0) {
            info = Juntar(info, wxString::Format(L"FCP da ST: base %s, valor %s.", Dinheiro(resumo.base_fcp_st), Dinheiro(resumo.v_fcp_st)));
        }
        item["info_adicional"] = info.Left(500).utf8_string();
        soma.base_st += resumo.base_st;
        soma.v_st += resumo.v_st;
        soma.base_fcp_st += resumo.base_fcp_st;
        soma.v_fcp_st += resumo.v_fcp_st;
        soma.v_ipi += resumo.v_ipi;
        nota["itens"].push_back(item);
    }

    wxString texto;
    for (const auto& origem : origens) {
        const Grupo& ide = origem.second->xml.ide;
        const wxString emissao = ide.Tem("dhEmi") ? ide.Texto("dhEmi") : ide.Texto("dEmi");
        texto = Juntar(texto, wxString::Format(L"Devolução de mercadoria da NF-e %s, série %s, de %s, chave %s.", ide.Texto("nNF"), ide.Texto("serie"), LeitorNFe::Data(emissao), origem.second->chave));
    }
    if (soma.v_st.Sinal() > 0) {
        texto = Juntar(texto, wxString::Format(L"ICMS ST da nota de origem, em outras despesas: base de cálculo %s, valor %s.", Dinheiro(soma.base_st), Dinheiro(soma.v_st)));
    }
    if (soma.v_fcp_st.Sinal() > 0) {
        texto = Juntar(texto, wxString::Format(L"FCP da ST, em outras despesas: base de cálculo %s, valor %s.", Dinheiro(soma.base_fcp_st), Dinheiro(soma.v_fcp_st)));
    }
    if (soma.v_ipi.Sinal() > 0) {
        texto = Juntar(texto, wxString::Format(L"IPI devolvido: %s.", Dinheiro(soma.v_ipi)));
    }
    const wxString motivo = Texto(devolucao, "/motivo");
    if (!motivo.empty()) {
        texto = Juntar(texto, "Motivo: " + motivo + (motivo.EndsWith(".") ? "" : "."));
    }
    nota["observacoes"]["complementar"] = texto.utf8_string();
    calculo.Calcular(nota);
    calculo.Conferir(nota);
    return nota;
}

wxString ClassNotaDevolucao::Gerar(const wxString& id)
{
    ClassDevolucaoCompra regras(database);
    regras.ConferirSituacao(id, "emitida");
    ClassCadastro cadastro("nota_fiscal", database);
    const ClassDevolucaoCompra::Previa previa = regras.Preparar(id);
    {
        Transacao valores(database); // para o total da nota e o da devolucao sairem dos mesmos
        regras.GravarValores(previa.devolucao);
        valores.Confirmar();
    }
    const Json nota = Montar(cadastro, regras, previa.devolucao);
    wxString nova;
    cadastro.Incluir(nota, [&](const Json& gravada) {
        nova = cadastro.Chave(gravada);
        regras.Prender(id);
        if (ClassDevolucaoCompra(database).Preparar(id).devolucao != previa.devolucao) {
            throw ERPException(L"A devolução, uma parcela ou o saldo de um lote mudou enquanto a nota era gerada. Tente de novo.");
        }
        database.Execute("UPDATE devolucao_compra SET situacao = 'N', falha = NULL, id_nota_fiscal = " + nova + " WHERE id = " + database.Escapar(id));
    });
    return nova;
}

bool ClassNotaDevolucao::Atrasada(const wxString& id) const
{
    return !database.Execute("SELECT 1 FROM devolucao_compra v JOIN nota_fiscal n ON n.id = v.id_nota_fiscal WHERE v.u_delete IS NULL AND n.situacao = 'C' AND v.situacao IN ('N', 'A') AND v.id = " +
        database.Escapar(id)).linhas.empty();
}

bool ClassNotaDevolucao::Descartar(const wxString& id)
{
    const DataSet dados = database.Execute("SELECT id_nota_fiscal FROM devolucao_compra WHERE u_delete IS NULL AND situacao = 'N' AND id = " + database.Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"Esta devolução não está mais com a nota gerada. Abra de novo.");
    }
    const wxString nota = dados.linhas[0][0];
    const ClassNotaFiscal regras(database);
    regras.ConferirExclusao(nota);
    ClassCadastro cadastro("nota_fiscal", database);
    cadastro.Excluir(cadastro.Ler(nota), [&](const Json&) {
        regras.ConferirExclusao(nota); // pode ter sido enviada agora mesmo
        NotaExcluida(nota);
        regras.DevolverNumero(nota);
        regras.SoltarAnterior(nota);
    });
    return !database.Execute("SELECT 1 FROM devolucao_compra WHERE situacao = 'D' AND id = " + database.Escapar(id)).linhas.empty();
}

// ---- Conferir

void ClassNotaDevolucao::ConferirNota(const Json& nota) const
{
    const wxString id = Texto(nota, "/id"), devolucao = Texto(nota, "/id_devolucao");
    const DataSet dados = database.Execute("SELECT situacao, id_nota_fiscal, v_total, id_fornecedor, id_empresa FROM devolucao_compra WHERE u_delete IS NULL AND id = " + database.Escapar(devolucao));
    if (dados.linhas.empty() || (!id.empty() && (dados.linhas[0][0] != "N" || dados.linhas[0][1] != id))) {
        throw ERPException(wxString::Format(L"Esta nota não é mais a da devolução de compra %s, e não pode ser usada. Exclua esta nota.", devolucao));
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    if (Texto(nota, "/cliente/id") != linha[3] || Texto(nota, "/empresa/id") != linha[4]) {
        throw ERPException(L"A empresa e o destinatário desta nota são os da devolução de compra, e não podem mudar.");
    }
    Decimal quantidades, devolvidas, total;
    for (const auto& item : database.Execute("SELECT id, valor_total FROM devolucao_compra_item WHERE u_delete IS NULL AND id_devolucao_compra = " + database.Escapar(devolucao)).linhas) {
        Decimal valor;
        Decimal::Ler(item[1], valor);
        const Json& itens = nota.at("itens");
        if (std::none_of(itens.begin(), itens.end(), [&](const Json& outro) {
                return Texto(outro, "/id_devolucao_item") == item[0] && Numero(outro, "/valor_total") == valor.Arredondar(2);
            })) {
            throw ERPException(L"Os itens desta nota não são mais os da devolução de compra. Exclua a nota, e gere de novo na tela da devolução.");
        }
        devolvidas += 1;
    }
    if (devolvidas != Decimal(static_cast<long long>(nota.at("itens").size()))) {
        throw ERPException(L"Os itens desta nota não são mais os da devolução de compra. Exclua a nota, e gere de novo na tela da devolução.");
    }
    Decimal::Ler(linha[2], total);
    if (Numero(nota, "/totais/v_total") != total.Arredondar(2)) {
        throw ERPException(wxString::Format(L"O total da nota ficou em %s, e o da devolução é %s. Os dois precisam ser iguais, porque é o valor que o fornecedor devolve. Confira os valores dos impostos.",
            Dinheiro(Numero(nota, "/totais/v_total")), Dinheiro(total.Arredondar(2))));
    }
}

void ClassNotaDevolucao::EnsaiarAutorizacao(const wxString& nota)
{
    const Ligada devolucao = Procurar(nota);
    if (devolucao.situacao != "N") {
        return;
    }
    ClassDevolucaoCompra regras(database);
    Transacao transacao(database); // sem confirmar
    database.Execute("UPDATE devolucao_compra SET situacao = 'A' WHERE id = " + devolucao.id);
    try {
        const ClassDevolucaoCompra::Previa previa = regras.Preparar(devolucao.id);
        for (const wxString& compra : regras.Compras(previa.devolucao)) {
            LerOrigem(database, compra);
        }
        regras.EfetivarPresa(previa);
    }
    catch (const ERPException& e) {
        throw ERPException(wxString::Format(L"A nota não foi enviada, porque a devolução de compra %s não poderia ser efetivada.\n\n", devolucao.id) + e.Mensagem() +
            L"\n\nSe for preciso mudar a devolução, abra a tela dela e clique em Desfazer, que exclui este rascunho.");
    }
}

void ClassNotaDevolucao::EnsaiarCancelamento(const wxString& nota)
{
    const Ligada devolucao = Procurar(nota);
    if (devolucao.situacao != "E") {
        return;
    }
    Transacao transacao(database); // sem confirmar
    try {
        ClassDevolucaoCompra(database).DesfazerPresa(devolucao.id, "C");
    }
    catch (const ERPException& e) {
        throw ERPException(wxString::Format(L"O cancelamento não foi enviado, porque a devolução de compra %s não poderia ser desfeita.\n\n", devolucao.id) + e.Mensagem());
    }
}

// ---- O que aconteceu com a nota

void ClassNotaDevolucao::GravarFalha(const wxString& devolucao, const wxString& falha)
{
    database.Execute("UPDATE devolucao_compra SET falha = " + database.Escapar(falha.Left(500)) + " WHERE id = " + database.Escapar(devolucao));
}

void ClassNotaDevolucao::NotaAutorizada(const wxString& nota)
{
    database.Execute("UPDATE devolucao_compra SET situacao = 'A', falha = NULL, id_nota_fiscal = " + database.Escapar(nota) + " WHERE u_delete IS NULL AND situacao = 'N' AND id = "
        "(SELECT id_devolucao FROM nota_fiscal WHERE id = " + database.Escapar(nota) + ")");
}

wxString ClassNotaDevolucao::Acompanhar(const wxString& nota)
{
    const Ligada devolucao = Procurar(nota);
    if (devolucao.situacao != "A") {
        return wxString();
    }
    bool financeiro = false;
    try {
        ClassDevolucaoCompra regras(database);
        const ClassDevolucaoCompra::Previa previa = regras.Preparar(devolucao.id);
        regras.Efetivar(previa);
        financeiro = previa.devolucao.at("financeiro").at("gera_financeiro") == true;
    }
    catch (const ERPException& e) { // a nota continua autorizada
        GravarFalha(devolucao.id, e.Mensagem());
        return wxString::Format(L"\n\nA devolução de compra %s ainda não foi efetivada: o estoque e o financeiro não mudaram. Resolva e clique em Efetivar, na tela dela.\n\n", devolucao.id) + e.Mensagem();
    }
    return wxString::Format(L"\n\nA devolução de compra %s foi efetivada: a mercadoria saiu do estoque%s.", devolucao.id, financeiro ? L", e o financeiro foi acertado" : L"");
}

wxString ClassNotaDevolucao::NotaCancelada(const wxString& nota)
{
    const Ligada devolucao = Procurar(nota);
    if (devolucao.situacao == "N" || devolucao.situacao == "A") {
        database.Execute("UPDATE devolucao_compra SET situacao = 'C', falha = NULL WHERE situacao IN ('N', 'A') AND id = " + devolucao.id);
        return wxString::Format(L"\n\nA devolução de compra %s foi cancelada junto.", devolucao.id);
    }
    if (devolucao.situacao != "E") {
        return wxString();
    }
    try {
        ClassDevolucaoCompra(database).Desfazer(devolucao.id);
    }
    catch (const ERPException& e) { // a nota continua cancelada
        GravarFalha(devolucao.id, e.Mensagem());
        return wxString::Format(L"\n\nA devolução de compra %s ainda não foi desfeita. Resolva e clique em Desfazer, na tela dela.\n\n", devolucao.id) + e.Mensagem();
    }
    return wxString::Format(L"\n\nA devolução de compra %s foi desfeita: a mercadoria voltou ao estoque, e o financeiro, ao que era.", devolucao.id);
}

void ClassNotaDevolucao::NotaCopiada(const wxString& anterior, const wxString& nova)
{
    database.Execute("UPDATE devolucao_compra SET id_nota_fiscal = " + database.Escapar(nova) + " WHERE situacao = 'N' AND id_nota_fiscal = " + database.Escapar(anterior));
}

void ClassNotaDevolucao::NotaExcluida(const wxString& nota)
{
    const Ligada devolucao = Procurar(nota);
    if (devolucao.situacao != "N") {
        return;
    }
    const DataSet anterior = database.Execute("SELECT id FROM nota_fiscal WHERE u_delete IS NULL AND id_substituta = " + database.Escapar(nota) + " ORDER BY id LIMIT 1");
    if (!anterior.linhas.empty()) {
        NotaCopiada(nota, anterior.linhas[0][0]);
        return;
    }
    database.Execute("UPDATE devolucao_compra SET situacao = 'D', falha = NULL, id_nota_fiscal = NULL WHERE id = " + devolucao.id);
}
