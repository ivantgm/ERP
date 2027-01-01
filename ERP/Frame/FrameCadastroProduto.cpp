#include "FrameCadastroProduto.h"
#include "ClassEstoque.h"
#include "ClassPreco.h"
#include "FramePrecoHistorico.h"
#include "FramePesquisaProduto.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

using Json = FrameCadastroProduto::Json;

static const Json::json_pointer CAMPO_CUSTO("/preco/preco_custo");
static const Json::json_pointer CAMPO_MARKUP("/preco/markup");
static const Json::json_pointer CAMPO_VENDA("/preco/preco_venda");
static const Json::json_pointer CAMPO_SEM_ESTOQUE("/nao_controla_estoque");

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Json::json_pointer(campo))).Strip(wxString::both);
}

FrameCadastroProduto::FrameCadastroProduto(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "produto", database)
{
    AdicionarBotao(L"&Histórico de preços", wxART_REPORT_VIEW, [this] {
        FramePrecoHistorico(this, Database(), Cadastro().Chave(Registro()), Texto(Registro(), "/sku")).ShowModal();
    });
    SetSize(FromDIP(wxSize(1040, 720)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroProduto::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaProduto>(this, Database());
}

// Valor de um campo numerico, que pode ter vindo como texto. Falso se estiver vazio.
static bool LerNumero(const Json& valor, double& numero)
{
    wxString texto = TextoDoJson(valor);
    texto.Replace(",", ".");
    return texto.ToCDouble(&numero);
}

// Vazio pode. Senao, nao pode ser negativo, nem zero se nao aceitar.
static void ConferirMinimo(const Json& registro, const char* campo, const wxString& nome, bool aceita_zero)
{
    double numero = 0;
    if (LerNumero(registro.at(Json::json_pointer(campo)), numero) && (numero < 0 || (numero == 0 && !aceita_zero))) {
        throw CampoException(wxString::Format(aceita_zero ? L"O campo \"%s\" não pode ser negativo." :
            L"O campo \"%s\" precisa ser maior que zero.", nome), campo);
    }
}

// Tamanho e ultimo digito, que confere os outros. Devolve o que esta errado, ou vazio.
static wxString ErroNoGTIN(const wxString& gtin)
{
    const size_t tamanho = gtin.length();
    if (!SoNumeros(gtin) || (tamanho != 8 && tamanho != 12 && tamanho != 13 && tamanho != 14)) {
        return L"O GTIN tem 8, 12, 13 ou 14 números.";
    }
    int soma = 0;
    for (size_t i = 0; i + 1 < tamanho; i++) { // da direita para a esquerda, os pesos sao 3, 1, 3...
        soma += (gtin[i].GetValue() - '0') * ((tamanho - i) % 2 == 0 ? 3 : 1);
    }
    return (10 - soma % 10) % 10 == static_cast<int>(gtin[tamanho - 1].GetValue() - '0') ? wxString() :
        wxString(L"O GTIN está errado: o último número não confere com os outros.");
}

void FrameCadastroProduto::AoMudarModo(void)
{
    Formulario()->AoMudar([this](const Json::json_pointer& campo) { // o formulario e refeito a cada registro
        if (campo == CAMPO_SEM_ESTOQUE && Formulario()->LerCampo(campo) == true) {
            Formulario()->EscolherOpcao(Json::json_pointer("/controle_lote"), "N"); // sem estoque, nao ha lote
        }
        else if (campo == CAMPO_CUSTO || campo == CAMPO_MARKUP || campo == CAMPO_VENDA) {
            AcertarPrecos(campo);
        }
    });
}

void FrameCadastroProduto::AcertarPrecos(const Json::json_pointer& campo)
{
    const Json tela = Formulario()->LerTela();
    Decimal custo, markup, venda;
    const bool tem_custo = Decimal::Ler(TextoDoJson(tela.at(CAMPO_CUSTO)), custo) && custo > 0;
    const bool tem_markup = Decimal::Ler(TextoDoJson(tela.at(CAMPO_MARKUP)), markup);
    const bool tem_venda = Decimal::Ler(TextoDoJson(tela.at(CAMPO_VENDA)), venda);
    const wxString ao_atualizar = Texto(tela, "/preco/ao_atualizar_custo");
    if (!tem_custo) {
        return;
    }
    // Um produto novo ainda nao tem preco para proteger: o custo completa o que falta.
    const bool completar = GetModo() == Modo::Novo && campo == CAMPO_CUSTO && tem_markup != tem_venda;
    if (tem_markup && (campo == CAMPO_MARKUP || (campo == CAMPO_CUSTO && ao_atualizar == "V") || (completar && tem_markup))) {
        Formulario()->Preencher(CAMPO_VENDA, ClassPreco::Venda(custo, markup).Json());
    }
    else if (tem_venda && (campo == CAMPO_VENDA || (campo == CAMPO_CUSTO && ao_atualizar == "M") || completar)) {
        Formulario()->Preencher(CAMPO_MARKUP, ClassPreco::Markup(custo, venda).Json());
    }
}

void FrameCadastroProduto::ConferirPrecos(const Json& registro)
{
    ConferirMinimo(registro, "/preco/preco_custo", L"Preço de custo", true);
    ConferirMinimo(registro, "/preco/preco_venda", L"Preço de venda", true);
    const Json& markup = registro.at(CAMPO_MARKUP);
    if (!TextoDoJson(markup).empty() && !(Decimal::DoJson(markup) > Decimal(-100))) {
        throw CampoException(L"O markup precisa ser maior que -100%. Com -100%, o preço de venda seria zero.", CAMPO_MARKUP.to_string());
    }
    const auto mudou = [&](const Json::json_pointer& campo) {
        return GetModo() == Modo::Edicao && TextoDoJson(registro.at(campo)) != TextoDoJson(Registro().at(campo));
    };
    if (mudou(CAMPO_CUSTO) && TextoDoJson(markup).empty() && Texto(registro, "/preco/ao_atualizar_custo") == "V") {
        avisos.push_back(L"O custo mudou e o preço de venda ficou igual, porque o markup está vazio.");
    }
    const Json& embalagens = registro.at("embalagens");
    if (mudou(CAMPO_VENDA) && std::any_of(embalagens.begin(), embalagens.end(), [](const Json& item) {
            return !TextoDoJson(item.at("preco_venda")).empty(); })) {
        avisos.push_back(L"O preço de venda mudou, e o das embalagens que têm preço próprio ficou igual.");
    }
}

void FrameCadastroProduto::ConferirSemEstoque(const Json& registro) const
{
    if (registro.at(CAMPO_SEM_ESTOQUE) != true) {
        return;
    }
    const std::string campo = CAMPO_SEM_ESTOQUE.to_string();
    const wxString tipo = Texto(registro, "/tipo");
    if (tipo == "K" || tipo == "C") {
        throw CampoException(L"O kit e o composto não têm estoque próprio. Marque Não controla estoque nos produtos que fazem parte.", campo);
    }
    if (Texto(registro, "/controle_lote") != "N") {
        throw CampoException(L"O produto que não controla estoque também não tem controle de lote. Escolha Sem lote, ou desmarque Não controla estoque.", campo);
    }
    const wxString saldo = GetModo() == Modo::Edicao && Registro().at(CAMPO_SEM_ESTOQUE) != true ?
        ClassEstoque(*Database()).OndeTemSaldo("produto", Texto(registro, "/id")) : wxString();
    if (!saldo.empty()) {
        throw CampoException(wxString::Format(L"Não controla estoque não pode ser marcado enquanto o produto tem estoque: %s.", saldo), campo);
    }
}

void FrameCadastroProduto::AoGravar(const Json& registro)
{
    ClassPreco(*Database()).Registrar(Texto(registro, "/id"));
}

void FrameCadastroProduto::AntesDeGravar(Json& registro)
{
    for (const char* campo : { "sku", "nome", "modelo" }) {
        registro[campo] = TextoDoJson(registro.at(campo)).Strip(wxString::both).utf8_string();
    }
    ConferirCodigos(registro);
    ConferirPrecos(registro);
    ConferirSemEstoque(registro);
    ConferirAtributos(registro);
    ConferirFamilia(registro, false);
    ConferirMedidas(registro);
    ConferirAnuncio(registro);
    ConferirFiscal(registro);
    ConferirKit(registro);
    ConferirComposicao(registro);
    ConferirEmbalagens(registro);
    ConferirEstoque(registro);
}

void FrameCadastroProduto::Gravar(void)
{
    avisos.clear();
    FrameCadastro::Gravar();
    if (avisos.empty()) {
        return;
    }
    wxString mensagem = L"O produto foi gravado, mas confira:";
    for (const wxString& aviso : avisos) {
        mensagem += "\n\n- " + aviso;
    }
    CallAfter([this, mensagem] { // depois de a tela voltar para a consulta
        wxMessageBox(mensagem, L"Atenção", wxOK | wxICON_WARNING, this);
    });
}

void FrameCadastroProduto::ConferirCodigos(Json& registro)
{
    const wxString id = Texto(registro, "/id"), gtin = Texto(registro, "/gtin"), barras = Texto(registro, "/codigo_barras");
    registro["gtin"] = gtin.utf8_string();
    registro["codigo_barras"] = barras.utf8_string();
    if (!gtin.empty()) {
        const wxString erro = ErroNoGTIN(gtin);
        if (!erro.empty()) {
            throw CampoException(erro, "/gtin");
        }
        if (!Texto(registro, "/motivo_sem_gtin").empty()) {
            throw CampoException(L"O produto tem GTIN. Deixe o motivo sem GTIN vazio.", "/motivo_sem_gtin");
        }
    }
    AvisarRepetido(gtin, id);
    AvisarRepetido(barras, id);

    ConferirMinimo(registro, "/codigo_balanca", L"Código na balança", false);
    ConferirMinimo(registro, "/validade_balanca", "Validade na etiqueta", true);
    if (!Texto(registro, "/codigo_balanca").empty() && !Texto(registro, "/unidade/sigla").IsSameAs("KG", false)) {
        throw CampoException(L"O código na balança é só do produto vendido por peso, com a unidade KG.", "/codigo_balanca");
    }
}

void FrameCadastroProduto::AvisarRepetido(const wxString& codigo, const wxString& id)
{
    if (codigo.empty()) {
        return;
    }
    const wxString valor = Database()->Escapar(codigo), outro = id.empty() ? wxString() : " AND p.id <> " + Database()->Escapar(id);
    const DataSet dados = Database()->Execute("SELECT p.sku, p.nome FROM produto p WHERE p.u_delete IS NULL" + outro +
        " AND (p.gtin = " + valor + " OR p.codigo_barras = " + valor + ") UNION SELECT p.sku, p.nome FROM produto_embalagem e "
        "JOIN produto p ON p.id = e.id_produto WHERE e.u_delete IS NULL AND p.u_delete IS NULL" + outro +
        " AND (e.gtin = " + valor + " OR e.codigo_barras = " + valor + ") LIMIT 1");
    if (!dados.linhas.empty()) {
        avisos.push_back(wxString::Format(L"O código de barras %s também está no produto %s - %s.", codigo, dados.linhas[0][0], dados.linhas[0][1]));
    }
}

void FrameCadastroProduto::ConferirMedidas(const Json& registro) const
{
    static const std::pair<const char*, const wchar_t*> CAMPOS[] = { { "/medidas/emb_altura", L"Altura" }, { "/medidas/emb_largura", L"Largura" },
        { "/medidas/emb_comprimento", L"Comprimento" }, { "/medidas/emb_peso", L"Peso com embalagem" } };
    std::string vazio;
    int preenchidos = 0;
    for (const auto& campo : CAMPOS) {
        ConferirMinimo(registro, campo.first, campo.second, false);
        if (!Texto(registro, campo.first).empty()) {
            preenchidos++;
        }
        else if (vazio.empty()) {
            vazio = campo.first;
        }
    }
    if (preenchidos > 0 && !vazio.empty()) {
        throw CampoException(L"Preencha a altura, a largura, o comprimento e o peso com embalagem, ou deixe os quatro vazios.", vazio);
    }
    ConferirMinimo(registro, "/medidas/peso_liquido", L"Peso líquido", false);
}

void FrameCadastroProduto::ConferirAnuncio(const Json& registro) const
{
    const wxString tipo = Texto(registro, "/anuncio/garantia_tipo");
    const bool prazo = !Texto(registro, "/anuncio/garantia_prazo").empty(), unidade = !Texto(registro, "/anuncio/garantia_unidade").empty();
    ConferirMinimo(registro, "/anuncio/garantia_prazo", "Prazo da garantia", false);
    if (tipo == "F" || tipo == "V") {
        if (!prazo || !unidade) {
            throw CampoException(L"A garantia precisa do prazo e da unidade dele.", prazo ? "/anuncio/garantia_unidade" : "/anuncio/garantia_prazo");
        }
    }
    else if (prazo || unidade) {
        throw CampoException(L"Há um prazo de garantia. Escolha se ela é de fábrica ou do vendedor, ou deixe o prazo e a unidade vazios.",
            "/anuncio/garantia_tipo");
    }
    ConferirMinimo(registro, "/anuncio/prazo_fabricacao", L"Prazo de fabricação", true);
}

void FrameCadastroProduto::ConferirFiscal(Json& registro)
{
    const wxString familia = Texto(registro, "/fiscal/familia_tributaria/id"), fci = Texto(registro, "/fiscal/fci").Upper();
    registro["fiscal"]["fci"] = fci.utf8_string(); // a estrutura manda gravar os tracos: e assim que ele vai na nota
    wxString sem_tracos = fci;
    sem_tracos.Replace("-", "");
    if (!fci.empty() && (sem_tracos.length() != 32 || !std::all_of(sem_tracos.begin(), sem_tracos.end(), [](const wxUniChar& letra) {
            return (letra >= '0' && letra <= '9') || (letra >= 'A' && letra <= 'F'); }))) {
        throw CampoException(L"O número da FCI tem 32 caracteres, só com números e as letras de A a F.", "/fiscal/fci");
    }
    wxString origem;
    if (!familia.empty()) {
        const DataSet dados = Database()->Execute("SELECT origem FROM familia_tributaria WHERE id = " + Database()->Escapar(familia));
        origem = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    }
    const bool pede_fci = origem == "3" || origem == "5" || origem == "8";
    if (!fci.empty() && !pede_fci) {
        throw CampoException(familia.empty() ? L"Para usar o número da FCI, escolha antes a família tributária." :
            L"O número da FCI só vale para as origens 3, 5 e 8, e a família tributária deste produto tem outra.", "/fiscal/fci");
    }
    if (fci.empty() && pede_fci) {
        avisos.push_back(wxString::Format(L"A origem %s, da família tributária, pede o número da FCI, que está vazio.", origem));
    }

    const wxString cnpj = Texto(registro, "/fiscal/cnpj_fabricante");
    if (!cnpj.empty() && cnpj.length() != 14) {
        throw CampoException(L"O fabricante precisa de um CNPJ, e não de um CPF.", "/fiscal/cnpj_fabricante");
    }
    if (cnpj.empty() && Texto(registro, "/fiscal/escala_relevante") == "N") {
        throw CampoException(L"Se a escala não é relevante, preencha o CNPJ do fabricante.", "/fiscal/cnpj_fabricante");
    }
}

// ---- Atributos e familia

void FrameCadastroProduto::ConferirAtributos(Json& registro) const
{
    std::set<wxString> nomes;
    for (Json& atributo : registro.at("atributos")) {
        for (const char* campo : { "nome", "valor", "unidade" }) {
            atributo[campo] = TextoDoJson(atributo.at(campo)).Strip(wxString::both).utf8_string();
        }
        const wxString nome = TextoDoJson(atributo.at("nome"));
        if (!nome.empty() && !nomes.insert(SemAcentos(nome)).second) {
            throw CampoException(wxString::Format(L"O atributo \"%s\" está repetido.", nome), "/atributos");
        }
    }
}

void FrameCadastroProduto::ConferirFamilia(Json& registro, bool restaurando)
{
    const wxString familia = Texto(registro, "/familia/id"), id = Texto(registro, "/id");
    if (familia.empty()) {
        return;
    }
    const DataSet dados = Database()->Execute("SELECT nome, opcao_1, opcao_2, opcao_3 FROM produto_familia WHERE id = " + Database()->Escapar(familia));
    if (dados.linhas.empty()) {
        return;
    }
    const wxString nome_familia = dados.linhas[0][0];
    std::vector<wxString> opcoes, valores; // sem acentos, na ordem da familia
    wxString faltam, combinacao;
    for (size_t i = 1; i < 4; i++) {
        const wxString opcao = dados.linhas[0][i].Strip(wxString::both);
        if (opcao.empty()) {
            continue;
        }
        Json& atributos = registro.at("atributos");
        const auto atributo = std::find_if(atributos.begin(), atributos.end(), [&](const Json& item) {
            return SemAcentos(TextoDoJson(item.at("nome"))) == SemAcentos(opcao); });
        if (atributo == atributos.end() || TextoDoJson(atributo->at("valor")).empty()) {
            faltam += (faltam.empty() ? "" : ", ") + opcao;
            continue;
        }
        (*atributo)["nome"] = opcao.utf8_string(); // escrito como na familia
        const wxString valor = (TextoDoJson(atributo->at("valor")) + " " + TextoDoJson(atributo->at("unidade"))).Strip(wxString::both);
        opcoes.push_back(SemAcentos(opcao));
        valores.push_back(SemAcentos(valor));
        combinacao += (combinacao.empty() ? "" : ", ") + opcao + " " + valor;
    }
    if (!faltam.empty()) {
        if (restaurando) {
            return;
        }
        throw CampoException(wxString::Format(L"A família \"%s\" pede um valor para: %s.\n\nInclua na aba Atributos.", nome_familia, faltam), "/atributos");
    }
    if (opcoes.empty()) {
        return;
    }

    std::map<wxString, std::map<wxString, wxString>> outros; // SKU, com o valor de cada atributo
    for (const auto& linha : Database()->Execute("SELECT p.sku, a.nome, a.valor, a.unidade FROM produto p JOIN produto_atributo a "
            "ON a.id_produto = p.id WHERE p.u_delete IS NULL AND a.u_delete IS NULL AND p.id_familia = " + Database()->Escapar(familia) +
            (id.empty() ? wxString() : " AND p.id <> " + Database()->Escapar(id))).linhas) {
        outros[linha[0]][SemAcentos(linha[1])] = SemAcentos((linha[2] + " " + linha[3]).Strip(wxString::both));
    }
    for (auto& outro : outros) {
        bool igual = true;
        for (size_t i = 0; i < opcoes.size(); i++) {
            igual = igual && outro.second[opcoes[i]] == valores[i];
        }
        if (igual) {
            throw CampoException(wxString::Format(L"O produto %s, da mesma família, já tem esta combinação: %s.", outro.first, combinacao), "/atributos");
        }
    }
    if (!restaurando) {
        CompararComFamilia(registro);
    }
}

void FrameCadastroProduto::CompararComFamilia(const Json& registro)
{
    const wxString id = Texto(registro, "/id");
    const std::pair<const wchar_t*, wxString> campos[] = { { L"categoria", Texto(registro, "/categoria/id") }, { L"marca", Texto(registro, "/marca/id") },
        { L"modelo", Texto(registro, "/modelo") }, { L"condição", Texto(registro, "/condicao") } };
    wxString diferentes, exemplo;
    std::set<size_t> vistos;
    for (const auto& linha : Database()->Execute("SELECT sku, id_categoria, id_marca, modelo, condicao FROM produto WHERE u_delete IS NULL "
            "AND id_familia = " + Database()->Escapar(Texto(registro, "/familia/id")) +
            (id.empty() ? wxString() : " AND id <> " + Database()->Escapar(id)) + " ORDER BY id").linhas) {
        for (size_t i = 0; i < std::size(campos); i++) {
            if (SemAcentos(linha[i + 1]) != SemAcentos(campos[i].second) && vistos.insert(i).second) {
                diferentes += (diferentes.empty() ? "" : ", ") + wxString(campos[i].first);
                exemplo += (exemplo.empty() ? "" : ", ") + linha[0];
            }
        }
    }
    if (!diferentes.empty()) {
        avisos.push_back(wxString::Format(L"Outros produtos da mesma família têm diferente: %s (%s). O Mercado Livre pede que sejam iguais em toda a família.",
            diferentes, exemplo));
    }
}

// ---- Kit e composicao

wxString FrameCadastroProduto::OndeEsta(const wxString& tabela, const wxString& coluna, const wxString& id) const
{
    if (id.empty()) {
        return wxString();
    }
    const DataSet dados = Database()->Execute("SELECT p.sku, p.nome FROM " + tabela + " i JOIN produto p ON p.id = i.id_produto "
        "WHERE i.u_delete IS NULL AND p.u_delete IS NULL AND i." + coluna + " = " + Database()->Escapar(id) + " ORDER BY p.id LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0] + " - " + dados.linhas[0][1];
}

void FrameCadastroProduto::ConferirItem(const Json& produto, const wxString& dono, const wxString& tipos_recusados, const std::string& lista) const
{
    const wxString id = TextoDoJson(produto.at("id")), nome = TextoDoJson(produto.at("sku")) + " - " + TextoDoJson(produto.at("nome"));
    if (id == dono) {
        throw CampoException(L"O produto não pode fazer parte dele mesmo.", lista);
    }
    const DataSet dados = Database()->Execute("SELECT tipo, u_delete FROM produto WHERE id = " + Database()->Escapar(id));
    if (dados.linhas.empty() || !dados.linhas[0][1].empty()) {
        throw CampoException(wxString::Format(L"O produto \"%s\" foi excluído. Tire da lista ou restaure antes.", nome), lista);
    }
    const wxString tipo = dados.linhas[0][0];
    if (tipos_recusados.Contains(tipo)) {
        throw CampoException(wxString::Format(tipo == "K" ? L"\"%s\" é um kit e não pode ficar dentro de outro produto." :
            L"\"%s\" é um composto e não pode ser ingrediente de outro.", nome), lista);
    }
}

void FrameCadastroProduto::ConferirKit(Json& registro) const
{
    const wxString id = Texto(registro, "/id"), tipo = Texto(registro, "/tipo");
    Json& itens = registro.at("kit");
    if (tipo != "K") {
        if (!itens.empty()) {
            throw CampoException(L"Só o tipo Kit tem produtos na aba Kit. Mude o tipo ou esvazie a lista.", "/kit");
        }
        return;
    }
    if (itens.empty()) {
        throw CampoException(L"O kit precisa de pelo menos um produto, na aba Kit.", "/kit");
    }
    const wxString onde = OndeEsta("produto_kit", "id_componente", id);
    if (!onde.empty()) {
        throw CampoException(wxString::Format(L"Este produto não pode virar um kit, porque já faz parte do kit %s.", onde), "/tipo");
    }

    // Em ordem, sem buracos, e os sem posicao no fim.
    std::stable_sort(itens.begin(), itens.end(), [](const Json& um, const Json& outro) {
        double a = HUGE_VAL, b = HUGE_VAL;
        LerNumero(um.at("posicao"), a);
        LerNumero(outro.at("posicao"), b);
        return a < b;
    });
    std::set<wxString> componentes;
    double soma = 0;
    size_t com_percentual = 0;
    for (size_t i = 0; i < itens.size(); i++) {
        const Json& componente = itens[i].at("componente");
        const wxString codigo = TextoDoJson(componente.at("id"));
        itens[i]["posicao"] = i + 1;
        if (codigo.empty()) {
            continue; // quem avisa e o campo requerido
        }
        ConferirItem(componente, id, "K", "/kit");
        if (!componentes.insert(codigo).second) {
            throw CampoException(wxString::Format(L"\"%s\" está mais de uma vez no kit. Use a quantidade.", TextoDoJson(componente.at("nome"))), "/kit");
        }
        double quantidade = 0, percentual = 0;
        if (LerNumero(itens[i].at("quantidade"), quantidade) && quantidade <= 0) {
            throw CampoException(L"A quantidade de cada produto do kit precisa ser maior que zero.", "/kit");
        }
        if (LerNumero(itens[i].at("percentual_nota"), percentual)) {
            if (percentual < 0) {
                throw CampoException(L"O percentual na nota não pode ser negativo.", "/kit");
            }
            com_percentual++;
            soma += percentual;
        }
    }
    if (com_percentual > 0 && com_percentual < itens.size()) {
        throw CampoException(L"Preencha o percentual na nota de todos os produtos do kit, ou de nenhum.", "/kit");
    }
    if (com_percentual > 0 && std::abs(soma - 100) > 0.0001) {
        throw CampoException(wxString::Format(L"Os percentuais na nota precisam somar 100, e somam %s.",
            FormatarNumero(wxString::FromCDouble(soma), 2)), "/kit");
    }
}

void FrameCadastroProduto::ConferirComposicao(const Json& registro) const
{
    const wxString id = Texto(registro, "/id"), tipo = Texto(registro, "/tipo");
    const Json& itens = registro.at("composicao");
    if (tipo == "K" || tipo == "C") {
        const wxString onde = OndeEsta("produto_composicao", "id_ingrediente", id);
        if (!onde.empty()) {
            throw CampoException(wxString::Format(L"Este produto não pode mudar para este tipo, porque é ingrediente de %s.", onde), "/tipo");
        }
    }
    if (tipo != "C") {
        if (!itens.empty()) {
            throw CampoException(L"Só o tipo Composto tem ingredientes na aba Composição. Mude o tipo ou esvazie a lista.", "/composicao");
        }
        return;
    }
    if (itens.empty()) {
        throw CampoException(L"O composto precisa de pelo menos um ingrediente, na aba Composição.", "/composicao");
    }
    std::set<wxString> ingredientes;
    for (const Json& item : itens) {
        const Json& ingrediente = item.at("ingrediente");
        const wxString codigo = TextoDoJson(ingrediente.at("id"));
        if (codigo.empty()) {
            continue; // quem avisa e o campo requerido
        }
        ConferirItem(ingrediente, id, "KC", "/composicao");
        if (!ingredientes.insert(codigo).second) {
            throw CampoException(wxString::Format(L"\"%s\" está mais de uma vez na composição.", TextoDoJson(ingrediente.at("nome"))), "/composicao");
        }
        double quantidade = 0;
        if (LerNumero(item.at("quantidade"), quantidade) && quantidade <= 0) {
            throw CampoException(L"A quantidade de cada ingrediente precisa ser maior que zero.", "/composicao");
        }
    }
}

void FrameCadastroProduto::ConferirEmbalagens(Json& registro)
{
    const wxString id = Texto(registro, "/id");
    std::set<wxString> unidades = { Texto(registro, "/unidade/id") }, codigos = { Texto(registro, "/gtin"), Texto(registro, "/codigo_barras") };
    for (Json& item : registro.at("embalagens")) {
        const wxString unidade = TextoDoJson(item.at("unidade").at("id")), sigla = TextoDoJson(item.at("unidade").at("sigla"));
        if (unidade.empty()) {
            continue; // quem avisa e o campo requerido
        }
        const auto falha = [&](const wxString& mensagem) { throw CampoException(wxString::Format("Embalagem %s: ", sigla) + mensagem, "/embalagens"); };
        if (!unidades.insert(unidade).second) {
            falha(L"a unidade já é a do produto ou a de outra embalagem dele.");
        }
        double fator = 0, preco = 0;
        if (LerNumero(item.at("fator"), fator) && fator <= 0) {
            falha(L"a quantidade de unidades precisa ser maior que zero.");
        }
        if (LerNumero(item.at("preco_venda"), preco) && preco < 0) {
            falha(L"o preço de venda não pode ser negativo.");
        }
        for (const char* campo : { "gtin", "codigo_barras" }) {
            const wxString codigo = TextoDoJson(item.at(campo)).Strip(wxString::both);
            item[campo] = codigo.utf8_string();
            const wxString erro = codigo.empty() || wxString(campo) != "gtin" ? wxString() : ErroNoGTIN(codigo);
            if (!erro.empty()) {
                falha(erro);
            }
            AvisarRepetido(codigo, id);
            if (!codigo.empty() && !codigos.insert(codigo).second) {
                avisos.push_back(wxString::Format(L"O código de barras %s está mais de uma vez neste produto.", codigo));
            }
        }
    }
}

void FrameCadastroProduto::ConferirEstoque(const Json& registro) const
{
    if (GetModo() != Modo::Edicao) {
        return;
    }
    const wxString tipo = Texto(registro, "/tipo");
    const bool sem_estoque = tipo == "K" || tipo == "C", mudou_lote = registro.at("controle_lote") != Registro().at("controle_lote");
    if (!mudou_lote && (!sem_estoque || registro.at("tipo") == Registro().at("tipo"))) {
        return;
    }
    const wxString saldo = ClassEstoque(*Database()).OndeTemSaldo("produto", Texto(registro, "/id"));
    if (!saldo.empty()) {
        throw CampoException(wxString::Format(mudou_lote ? L"O controle de lote não pode mudar enquanto o produto tem estoque: %s." :
            L"O produto não pode mudar para este tipo enquanto tem estoque: %s.", saldo), mudou_lote ? "/controle_lote" : "/tipo");
    }
}

void FrameCadastroProduto::AntesDeExcluir(const Json& registro)
{
    const wxString saldo = ClassEstoque(*Database()).OndeTemSaldo("produto", Texto(registro, "/id"));
    if (!saldo.empty()) {
        throw ERPException(wxString::Format(L"Este produto não pode ser excluído, porque ainda tem estoque: %s.\n\nAcerte o estoque antes, ou só desmarque Ativo.", saldo));
    }
    const wxString id = Texto(registro, "/id"), kit = OndeEsta("produto_kit", "id_componente", id);
    const wxString onde = kit.empty() ? OndeEsta("produto_composicao", "id_ingrediente", id) : kit;
    if (!onde.empty()) {
        throw ERPException(wxString::Format(L"Este produto não pode ser excluído: ele faz parte de %s.\n\nTire de lá antes, ou só desmarque Ativo.", onde));
    }
}

void FrameCadastroProduto::AntesDeRestaurar(const Json& registro)
{
    Json copia = registro; // as conferencias tambem acertam os textos
    ConferirFamilia(copia, true);
    ConferirKit(copia);
    ConferirComposicao(copia);
}
