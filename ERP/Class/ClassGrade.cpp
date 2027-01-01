#include "ClassGrade.h"
#include "ClassPreco.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>

using Json = ClassGrade::Json;

static const size_t MAXIMO_SKU = 50, MAXIMO_NOME = 120, MAXIMO_INICIO = 25;

ClassGrade::ClassGrade(ClassDatabase& database, const wxString& familia)
    : database(database), familia(familia)
{
    const DataSet dados = database.Execute("SELECT nome, opcao_1, opcao_2, opcao_3 FROM produto_familia WHERE u_delete IS NULL AND id = " +
        database.Escapar(familia));
    if (dados.linhas.empty()) {
        throw ERPException(L"Esta família não existe mais.");
    }
    nome = dados.linhas[0][0];
    for (size_t i = 1; i < 4; i++) {
        const wxString opcao = dados.linhas[0][i].Strip(wxString::both);
        if (!opcao.empty()) {
            opcoes.push_back({ opcao, {} });
        }
    }
    if (opcoes.empty()) {
        throw ERPException(L"Para gerar a grade, preencha antes ao menos uma opção da família, como Cor ou Tamanho.");
    }
    for (const auto& linha : database.Execute("SELECT sku FROM produto").linhas) {
        skus.insert(linha[0].Lower());
    }
    LerExistentes();
    LerModelos();
}

wxString ClassGrade::Combinacao(const Textos& valores)
{
    wxString texto;
    for (const wxString& valor : valores) {
        texto += SemAcentos(valor) + "\n";
    }
    return texto;
}

wxString ClassGrade::Codigo(const wxString& valor)
{
    wxString codigo;
    for (const wxUniChar& letra : SemAcentos(valor).Upper()) {
        if ((letra >= 'A' && letra <= 'Z') || (letra >= '0' && letra <= '9')) {
            codigo += letra;
        }
    }
    return codigo;
}

void ClassGrade::LerExistentes(void)
{
    std::map<wxString, std::map<wxString, wxString>> atributos; // produto, com o valor de cada atributo
    for (const auto& linha : database.Execute("SELECT a.id_produto, a.nome, a.valor, a.unidade FROM produto_atributo a JOIN produto p "
            "ON p.id = a.id_produto WHERE a.u_delete IS NULL AND p.id_familia = " + database.Escapar(familia) + " ORDER BY a.id").linhas) {
        atributos[linha[0]][SemAcentos(linha[1])] = (linha[2] + " " + linha[3]).Strip(wxString::both);
    }
    // Primeiro os que nao foram excluidos, e destes, o ultimo: a combinacao fica com o primeiro que aparecer.
    for (const auto& linha : database.Execute("SELECT id, sku, u_delete, ts_delete FROM produto WHERE id_familia = " + database.Escapar(familia) +
            " ORDER BY u_delete IS NOT NULL, ts_delete DESC, id").linhas) {
        Existente produto{ linha[0], linha[1], {}, wxString() };
        for (Opcao& opcao : opcoes) {
            const wxString valor = atributos[linha[0]][SemAcentos(opcao.nome)];
            produto.valores.push_back(valor);
            const bool repetido = std::any_of(opcao.valores.begin(), opcao.valores.end(), [&](const wxString& outro) {
                return SemAcentos(outro) == SemAcentos(valor); });
            if (linha[2].empty() && !valor.empty() && !repetido) {
                opcao.valores.push_back(valor);
            }
        }
        if (!linha[2].empty()) {
            const Json dia = linha[3].Left(10).utf8_string();
            produto.exclusao = wxString::Format(L"por %s em %s", ClassUsuario(database).Nome(linha[2]), DataNaTela(dia));
        }
        existentes.insert({ Combinacao(produto.valores), produto });
    }
}

void ClassGrade::LerModelos(void)
{
    wxString do_nome;
    for (const wxUniChar& letra : SemAcentos(nome).Upper()) { // "Camiseta basica" vira CAMISETA-BASICA
        const bool serve = (letra >= 'A' && letra <= 'Z') || (letra >= '0' && letra <= '9');
        do_nome += serve ? wxString(letra) : wxString(do_nome.empty() || do_nome.EndsWith("-") ? "" : "-");
    }
    do_nome = do_nome.Left(MAXIMO_INICIO);
    while (do_nome.EndsWith("-")) {
        do_nome.RemoveLast();
    }

    // Kit nao: os produtos dele nao mudam sozinhos com a cor ou o tamanho.
    for (const auto& linha : database.Execute("SELECT id, sku, nome, id_unidade, controle_lote, preco_venda FROM produto WHERE u_delete IS NULL "
            "AND tipo <> 'K' AND id_familia = " + database.Escapar(familia) + " ORDER BY id").linhas) {
        wxString inicio = linha[1].Upper();
        const auto existente = std::find_if(existentes.begin(), existentes.end(), [&](const auto& item) { return item.second.id == linha[0]; });
        bool tirou = existente != existentes.end();
        for (size_t i = opcoes.size(); tirou && i-- > 0;) { // CAMISETA-AZUL-M volta a ser CAMISETA
            wxString resto;
            tirou = inicio.EndsWith("-" + Codigo(existente->second.valores[i]), &resto) && !resto.empty();
            inicio = tirou ? resto : inicio;
        }
        modelos.push_back({ linha[1] + " - " + linha[2], { linha[0], linha[3], linha[4], linha[5] }, tirou ? inicio : do_nome });
    }
    const DataSet un = database.Execute("SELECT id FROM unidade WHERE u_delete IS NULL AND sigla = 'UN' LIMIT 1");
    modelos.push_back({ L"(nenhum)", { wxString(), un.linhas.empty() ? wxString() : un.linhas[0][0], "V", wxString() }, do_nome });
}

std::vector<ClassGrade::Item> ClassGrade::Combinar(const std::vector<Textos>& valores, const wxString& inicio_sku) const
{
    std::vector<Textos> listas;
    size_t total = 1;
    for (const Textos& lista : valores) {
        Textos limpa;
        std::set<wxString> vistos;
        for (const wxString& valor : lista) {
            const wxString texto = valor.Strip(wxString::both);
            if (!texto.empty() && vistos.insert(SemAcentos(texto)).second) {
                limpa.push_back(texto);
            }
        }
        total *= limpa.size();
        if (total > MAXIMO) {
            throw ERPException(wxString::Format(L"São mais de %zu combinações. Informe menos valores e gere em partes.", static_cast<size_t>(MAXIMO)));
        }
        listas.push_back(limpa);
    }
    std::vector<Item> itens;
    std::set<wxString> usados;
    for (size_t i = 0; i < total; i++) { // a ultima opcao muda primeiro
        Item item;
        size_t resto = i;
        for (size_t j = listas.size(); j-- > 0;) {
            item.valores.insert(item.valores.begin(), listas[j][resto % listas[j].size()]);
            resto /= listas[j].size();
        }
        const auto existente = existentes.find(Combinacao(item.valores));
        if (existente != existentes.end()) {
            const bool excluido = !existente->second.exclusao.empty();
            item.sku = existente->second.sku;
            (excluido ? item.excluido : item.existente) = excluido ? existente->second.id : existente->second.sku;
            item.situacao = excluido ? L"Excluído " + existente->second.exclusao + L". Será restaurado" : wxString(L"Já existe");
            item.criar = excluido;
        }
        else {
            wxString sku = inicio_sku.Strip(wxString::both).Upper();
            for (const wxString& valor : item.valores) {
                const wxString codigo = Codigo(valor);
                sku += (sku.empty() || codigo.empty() ? "" : "-") + codigo;
            }
            item.sku = sku.Left(MAXIMO_SKU);
            for (int n = 2; skus.count(item.sku.Lower()) > 0 || usados.count(item.sku.Lower()) > 0; n++) {
                const wxString fim = wxString::Format("-%d", n);
                item.sku = sku.Left(MAXIMO_SKU - fim.length()) + fim;
            }
            usados.insert(item.sku.Lower());
            item.situacao = L"Será criado";
        }
        item.nome = nome;
        for (const wxString& valor : item.valores) {
            item.nome += " " + valor;
        }
        item.nome = item.nome.Left(MAXIMO_NOME).Strip(wxString::both);
        itens.push_back(item);
    }
    return itens;
}

void ClassGrade::ConferirSKU(const wxString& sku) const
{
    if (sku.empty()) {
        throw ERPException(L"Preencha o SKU.");
    }
    if (sku.length() > MAXIMO_SKU) {
        throw ERPException(wxString::Format(L"O SKU pode ter até %zu letras e números.", MAXIMO_SKU));
    }
    if (skus.count(sku.Lower()) == 0) {
        return;
    }
    const DataSet dados = database.Execute("SELECT nome, u_delete, ts_delete FROM produto WHERE " + database.SqlMinusculas("sku") + " = " +
        database.SqlMinusculas(database.Escapar(sku)) + " ORDER BY u_delete IS NOT NULL LIMIT 1");
    const std::vector<wxString> produto = dados.linhas.empty() ? std::vector<wxString>(3) : dados.linhas[0];
    const Json dia = produto[2].Left(10).utf8_string();
    throw ERPException(wxString::Format(L"O SKU \"%s\" já é do produto \"%s\".", sku, produto[0]) + (produto[1].empty() ? wxString() :
        wxString::Format(L"\n\nEle foi excluído por %s em %s. Para usar de novo, restaure pelo Localizar do cadastro de produtos.",
            ClassUsuario(database).Nome(produto[1]), DataNaTela(dia))));
}

Json ClassGrade::NovoProduto(ClassCadastro& cadastro, const Comum& comum) const
{
    Json registro = comum.modelo.empty() ? cadastro.Novo() : cadastro.Ler(comum.modelo);
    registro["id"] = nullptr;
    registro["ativo"] = true;
    registro["codigo_balanca"] = nullptr;
    for (const char* campo : { "gtin", "codigo_barras" }) {
        registro[campo] = "";
        for (Json& embalagem : registro.at("embalagens")) {
            embalagem[campo] = "";
        }
    }
    registro["fiscal"]["fci"] = "";
    registro["fotos"] = Json::array();
    cadastro.PorColuna(registro, { "id_familia", familia });
    cadastro.PorColuna(registro, { "id_unidade", comum.unidade });
    cadastro.PorColuna(registro, { "controle_lote", comum.controle_lote });
    cadastro.PorColuna(registro, { "preco_venda", comum.preco_venda });
    registro["fornecedores"] = Json::array(); // o codigo do fornecedor e de um produto so
    Json& preco = registro.at("preco");
    const Decimal custo = Decimal::DoJson(preco.at("preco_custo"));
    Decimal venda;
    if (!Decimal::Ler(comum.preco_venda, venda)) {
        preco["markup"] = nullptr;
    }
    else if (custo > 0 && ClassPreco::Venda(custo, Decimal::DoJson(preco.at("markup"))) != venda) { // o preco mudou na grade
        preco["markup"] = ClassPreco::Markup(custo, venda).Json();
    }
    return registro;
}

ClassGrade::Resultado ClassGrade::Criar(const std::vector<Item>& itens, const Comum& comum)
{
    if (comum.unidade.empty()) {
        throw ERPException(L"Escolha a unidade.");
    }
    ClassCadastro cadastro("produto", database);
    const Json base = NovoProduto(cadastro, comum);
    Resultado resultado;
    for (const Item& item : itens) {
        if (!item.criar) {
            continue;
        }
        try {
            if (!item.excluido.empty()) {
                cadastro.Restaurar(item.excluido);
                resultado.restaurados++;
                continue;
            }
            Json registro = base;
            registro["sku"] = item.sku.utf8_string();
            registro["nome"] = item.nome.utf8_string();
            Json& atributos = registro.at("atributos");
            for (size_t i = 0; i < opcoes.size(); i++) {
                auto atributo = std::find_if(atributos.begin(), atributos.end(), [&](const Json& outro) {
                    return SemAcentos(TextoDoJson(outro.at("nome"))) == SemAcentos(opcoes[i].nome); });
                if (atributo == atributos.end()) {
                    atributos.push_back(cadastro.NovoItem(Json::json_pointer("/atributos")));
                    atributo = atributos.end() - 1;
                }
                const wxString unidade = TextoDoJson(atributo->at("unidade")); // "220 V" fica como no modelo, com a unidade a parte
                wxString valor = item.valores[i], sem_unidade;
                const bool tem_unidade = !unidade.empty() && valor.EndsWith(" " + unidade, &sem_unidade);
                (*atributo)["nome"] = opcoes[i].nome.utf8_string();
                (*atributo)["valor"] = (tem_unidade ? sem_unidade.Strip(wxString::both) : valor).utf8_string();
                (*atributo)["unidade"] = tem_unidade ? unidade.utf8_string() : std::string();
            }
            cadastro.Incluir(registro, [&](const Json& gravado) { ClassPreco(database).Registrar(TextoDoJson(gravado.at("id"))); });
            resultado.criados++;
        }
        catch (const ERPException& e) {
            throw ERPException(wxString::Format(L"O produto %s não pôde ser gravado.\n\n%s", item.sku, e.Mensagem()) +
                (resultado.criados + resultado.restaurados == 0 ? wxString() :
                    wxString::Format(L"\n\nOs %zu anteriores foram gravados.", resultado.criados + resultado.restaurados)));
        }
    }
    return resultado;
}
