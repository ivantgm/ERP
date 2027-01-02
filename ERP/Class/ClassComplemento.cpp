#include "ClassComplemento.h"
#include "Util.h"
#include <algorithm>

using Json = ClassComplemento::Json;

static wxString Texto(const Json& objeto, const char* campo)
{
    return TextoDoJson(objeto.at(campo)).Strip(wxString::both);
}

static Decimal Numero(const Json& objeto, const char* campo)
{
    return Decimal::DoJson(objeto.at(campo));
}

bool ClassComplemento::EhComplementar(ClassDatabase& database, const Json& nota)
{
    return !database.Execute("SELECT 1 FROM natureza_operacao WHERE finalidade = 2 AND id = " +
        database.Escapar(Texto(nota.at("natureza"), "id"))).linhas.empty();
}

Decimal ClassComplemento::Preco(const Json& item)
{
    return Numero(item, Texto(item, "preco_final").empty() ? "valor_unitario" : "preco_final");
}

wxString ClassComplemento::PrecoNaTela(const Decimal& preco)
{
    const wxString texto = preco.Texto(2);
    return FormatarNumero(texto, static_cast<int>(texto.AfterFirst('.').length()));
}

void ClassComplemento::ConferirOriginal(const Json& original) const
{
    const wxString situacao = Texto(original, "situacao");
    if (situacao != "A") { // rejeicoes 267 e 686
        throw ERPException(situacao == "C" ? L"Esta nota foi cancelada, e a Sefaz não aceita complementar uma nota cancelada." :
            L"Só uma nota autorizada pela Sefaz pode ser complementada.");
    }
    if (EhComplementar(database, original)) { // rejeicao 268
        throw ERPException(L"Esta nota já é uma complementar, e a Sefaz não aceita complementar outra complementar. Abra a nota original.");
    }
}

wxString ClassComplemento::Natureza(const Json& original) const
{
    const DataSet naturezas = database.Execute("SELECT c.id, o.entrada_saida FROM natureza_operacao o LEFT JOIN natureza_operacao c "
        "ON c.finalidade = 2 AND c.ativo = 1 AND c.u_delete IS NULL AND c.entrada_saida = o.entrada_saida WHERE o.id = " +
        database.Escapar(Texto(original.at("natureza"), "id")) + " ORDER BY c.id LIMIT 1");
    if (naturezas.linhas.empty() || naturezas.linhas[0][0].empty()) {
        throw ERPException(wxString::Format(L"Falta uma natureza da operação de nota complementar, de %s. Inclua em Cadastros > Fiscal > "
            L"Naturezas de operação, com a finalidade Complementar.", !naturezas.linhas.empty() && naturezas.linhas[0][1] == "E" ? L"entrada" : L"saída"));
    }
    return naturezas.linhas[0][0];
}

Json ClassComplemento::Criar(Json nova, const Json& original, Tipo tipo, const std::vector<Decimal>& digitado) const
{
    ConferirOriginal(original);
    for (const char* campo : { "empresa", "cliente", "destinatario", "consumidor_final" }) {
        nova[campo] = original.at(campo);
    }
    ClassCadastro("nota_fiscal", database).PorColuna(nova, { "id_natureza", Natureza(original) });
    nova["modelo"] = "55"; // tambem a de uma NFC-e
    nova["presenca"] = "0"; // nao se aplica
    nova["transporte"]["mod_frete"] = "9"; // sem frete
    nova["referencias"] = Json::array({ { { "id", nullptr }, { "chave", original.at("autorizacao").at("chave") } } });
    const wxString data = Texto(original, "data_emissao");
    nova["observacoes"]["complementar"] = wxString::Format(L"Nota complementar de %s da %s %s, série %s, de %s.",
        tipo == Tipo::Preco ? L"preço" : tipo == Tipo::Quantidade ? L"quantidade" : L"imposto", Texto(original, "modelo") == "65" ? "NFC-e" : "NF-e",
        Texto(original, "numero"), Texto(original, "serie"), data.Mid(8, 2) + "/" + data.Mid(5, 2) + "/" + data.Left(4)).utf8_string();

    ClassNotaFiscal calculo(database);
    const Json& itens = original.at("itens");
    Json& novos = nova["itens"] = Json::array();
    for (size_t i = 0; i < itens.size() && i < digitado.size(); i++) {
        if (digitado[i].Sinal() == 0) {
            continue;
        }
        const Json& antes = itens[i];
        const wxString nome = wxString::Format(L"No item %zu (%s)", i + 1, Texto(antes, "descricao"));
        Json item = antes;
        item["id"] = item["id_devolucao_item"] = nullptr;
        item["lotes"] = Json::array();
        for (const char* campo : { "preco_final", "desconto", "frete", "seguro", "outras", "ref_item" }) {
            item[campo] = nullptr;
        }
        for (const char* campo : { "ref_chave", "alterados", "a_mao" }) {
            item[campo] = "";
        }
        if (tipo == Tipo::Quantidade) {
            item["quantidade"] = digitado[i].Json();
            const Decimal quantidade = Numero(antes, "quantidade"), desconto = Numero(antes, "desconto"); // o mesmo, por unidade
            if (desconto.Sinal() && quantidade.Sinal()) {
                item["desconto"] = (desconto * digitado[i] / quantidade).Arredondar(2).Json();
            }
        }
        else {
            item["quantidade"] = item["valor_unitario"] = item["valor_total"] = 0;
        }
        if (tipo == Tipo::Preco) {
            if (!(digitado[i] > Preco(antes))) {
                throw ERPException(nome + L", o preço certo precisa ser maior que o da nota. A nota complementar só aumenta: para diminuir, "
                    L"a nota é a de crédito, que o ERP ainda não tem.");
            }
            Json certo = antes; // a nota como devia ter saido, com os mesmos impostos
            certo[Texto(antes, "preco_final").empty() ? "valor_unitario" : "preco_final"] = digitado[i].Json();
            calculo.CalcularItem(nova, certo);
            const Decimal diferenca = Numero(certo, "valor_total") - Numero(antes, "valor_total");
            if (diferenca.Sinal() <= 0) {
                throw ERPException(nome + L", a diferença de preço é menor que um centavo.");
            }
            item["valor_total"] = diferenca.Json();
            const wxString info = Texto(antes, "info_adicional");
            item["info_adicional"] = ((info.empty() ? wxString() : info + ". ") + wxString::Format(L"Diferença de preço, de R$ %s para R$ %s, em %s %s",
                PrecoNaTela(Preco(antes)), PrecoNaTela(digitado[i]),
                FormatarNumero(Texto(antes, "quantidade"), 0), Texto(antes, "unidade"))).Left(500).utf8_string();
        }
        novos.push_back(item);
    }
    if (novos.empty()) {
        throw ERPException(tipo == Tipo::Preco ? L"Digite o preço certo em pelo menos um item." : tipo == Tipo::Quantidade ?
            L"Digite a quantidade que faltou em pelo menos um item." : L"Marque pelo menos um item.");
    }
    calculo.Calcular(nova);
    return nova;
}

void ClassComplemento::Conferir(const Json& nota) const
{
    if (Texto(nota, "modelo") != "55") {
        throw CampoException(L"A nota complementar é sempre uma NF-e, mesmo a de uma NFC-e. Mude o modelo.", "/modelo");
    }
    const Json& itens = nota.at("itens");
    if (std::any_of(itens.begin(), itens.end(), [](const Json& item) { return !Texto(item, "ref_chave").empty(); })) {
        throw CampoException(L"Na nota complementar, a chave da nota original vai na aba Referências, e não nos itens.", "/referencias");
    }
    if (nota.at("referencias").size() != 1) { // rejeicoes 254 e 255
        throw CampoException(L"A nota complementar precisa da chave da nota original, só dela, na aba Referências.", "/referencias");
    }
    const wxString chave = Texto(nota.at("referencias")[0], "chave"), empresa = database.Escapar(Texto(nota.at("empresa"), "id"));
    const DataSet dona = database.Execute("SELECT cpf_cnpj FROM pessoa WHERE id = " + empresa);
    if (!dona.linhas.empty() && !dona.linhas[0][0].empty() && chave.Mid(6, 14) != dona.linhas[0][0].Right(14).Upper() &&
            chave.Mid(6, 14) != "000" + dona.linhas[0][0]) { // rejeicao 269
        throw CampoException(L"A nota original, na aba Referências, é de outro CNPJ. A complementar só pode ser de uma nota da mesma empresa.", "/referencias");
    }
    const DataSet original = database.Execute("SELECT n.situacao, o.finalidade FROM nota_fiscal n LEFT JOIN natureza_operacao o ON o.id = n.id_natureza "
        "WHERE n.u_delete IS NULL AND n.id_empresa = " + empresa + " AND n.chave = " + database.Escapar(chave) + " LIMIT 1");
    if (!original.linhas.empty() && original.linhas[0][0] != "A") { // rejeicoes 267 e 686
        throw CampoException(original.linhas[0][0] == "C" ? L"A nota original, na aba Referências, foi cancelada, e não pode ser complementada." :
            L"A nota original, na aba Referências, não está autorizada pela Sefaz, e não pode ser complementada.", "/referencias");
    }
    if (!original.linhas.empty() && original.linhas[0][1] == "2") { // rejeicao 268
        throw CampoException(L"A nota da aba Referências já é uma complementar. Use a chave da nota original.", "/referencias");
    }
    int numero = 0;
    for (const Json& item : itens) {
        numero++;
        bool tem = Numero(item, "valor_total").Sinal() != 0;
        for (const char* grupo : { "icms", "ipi", "pis", "cofins", "reforma" }) {
            for (const auto& campo : item.at(grupo).items()) {
                tem = tem || (campo.key()[0] == 'v' && campo.key() != "vUnid" && campo.key() != "vAliqProd" && Decimal::DoJson(campo.value()).Sinal() != 0);
            }
        }
        if (!tem) {
            throw CampoException(wxString::Format(L"No item %d (%s), falta o que complementar: o valor total, no de preço, ou o imposto que faltou, nas abas "
                L"dos impostos. Se este item estava certo na nota original, exclua daqui.", numero, Texto(item, "descricao")), "/itens");
        }
    }
}
