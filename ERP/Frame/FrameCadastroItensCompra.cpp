#include "FrameCadastroItensCompra.h"
#include "Util.h"

using Json = FrameCadastroItensCompra::Json;
using Caminho = Json::json_pointer;

static const int CASAS_UNITARIO = 10; // como na nota

FrameCadastroItensCompra::FrameCadastroItensCompra(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, layout, database), compra(*database)
{
}

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

Json FrameCadastroItensCompra::Numero(const wxString& texto)
{
    Decimal numero;
    return Decimal::Ler(texto, numero) ? numero.Json() : Json();
}

void FrameCadastroItensCompra::Tentar(wxWindow* janela, const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, janela);
    }
}

Json FrameCadastroItensCompra::Lookup(const char* campo, const wxString& id, bool do_item)
{
    const Json* no = &Cadastro().Estrutura();
    std::string caminho = (do_item ? "/itens" : "") + std::string(campo);
    for (Caminho resto(caminho); !resto.empty();) { // "/financeiro/plano_contas" fica em campos.financeiro.campos.plano_contas
        const size_t fim = caminho.find('/', 1);
        no = &no->at("campos").at(caminho.substr(1, fim - 1));
        caminho = fim == std::string::npos ? std::string() : caminho.substr(fim);
        resto = Caminho(caminho);
    }
    return Cadastro().LerLookup(*no, id);
}

// ---- O cabecalho

void FrameCadastroItensCompra::Comecar(Json& registro)
{
    const DataSet empresas = Database()->Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    if (empresas.linhas.size() == 1) { // com uma so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_empresa", empresas.linhas[0][0] });
        Cadastro().PorColuna(registro, { "id_local", compra.LocalUnico(empresas.linhas[0][0]) });
    }
    plano_sugerido = compra.PlanoSugerido(wxString());
    Cadastro().PorColuna(registro, { "id_plano_contas", plano_sugerido });
}

void FrameCadastroItensCompra::TrocarEmpresa(void)
{
    const Json tela = Formulario()->LerTela();
    const wxString empresa = Texto(tela, "/empresa/id"), local = Texto(tela, "/local/id");
    if (empresa.empty()) {
        return;
    }
    if (!local.empty() && !Database()->Execute("SELECT 1 FROM local_estoque WHERE id = " + Database()->Escapar(local) + " AND id_empresa = " +
            Database()->Escapar(empresa)).linhas.empty()) {
        return;
    }
    Formulario()->Preencher(Caminho("/local"), Lookup("/local", compra.LocalUnico(empresa))); // o outro era de outra empresa
}

void FrameCadastroItensCompra::SugerirPlano(void)
{
    const Json tela = Formulario()->LerTela();
    const wxString fornecedor = Texto(tela, "/fornecedor/id"), plano = Texto(tela, "/financeiro/plano_contas/id");
    if (fornecedor.empty() || (!plano.empty() && plano != plano_sugerido)) {
        return;
    }
    plano_sugerido = compra.PlanoSugerido(fornecedor);
    if (plano_sugerido != plano) {
        Formulario()->Preencher(Caminho("/financeiro/plano_contas"), Lookup("/financeiro/plano_contas", plano_sugerido));
    }
}

// ---- O item

void FrameCadastroItensCompra::LigarItem(PanelJson& formulario)
{
    const auto preenchidos = std::make_shared<Preenchidos>();
    (*preenchidos)["/fator"] = 1; // o valor inicial
    formulario.AoMudar([this, &formulario, preenchidos](const Caminho& campo) {
        Tentar(&formulario, [&] { AoMudarItem(formulario, *preenchidos, campo); });
    });
    formulario.AoSair([this, &formulario, preenchidos](const Caminho& campo) {
        if (GetModo() != Modo::Consulta) {
            formulario.CallAfter([this, &formulario, preenchidos, campo] { Tentar(&formulario, [&] { AoSairDoItem(formulario, *preenchidos, campo); }); });
        }
    });
}

static bool Iguais(const Json& um, const Json& outro)
{
    return um.is_number() && outro.is_number() ? Decimal::DoJson(um) == Decimal::DoJson(outro) : TextoDoJson(um) == TextoDoJson(outro);
}

bool FrameCadastroItensCompra::Completar(PanelJson& formulario, Preenchidos& preenchidos, const std::string& campo, const Json& valor)
{
    const Json tela = formulario.LerTela().at(Caminho(campo)), atual = tela.is_object() ? tela.at("id") : tela;
    const auto preenchido = preenchidos.find(campo);
    if (!TextoDoJson(atual).empty() && (preenchido == preenchidos.end() || !Iguais(preenchido->second, atual))) {
        return false;
    }
    preenchidos[campo] = valor.is_object() ? valor.at("id") : valor;
    formulario.Preencher(Caminho(campo), valor);
    return true;
}

// O que o fornecedor usa para este produto, e o resto do cadastro dele.
void FrameCadastroItensCompra::PorProduto(PanelJson& formulario, Preenchidos& preenchidos, const ClassCompra::Ligacao& ligacao)
{
    const auto texto = [&](const char* campo, const wxString& valor) {
        if (!valor.empty() && formulario.LerTela().contains(Caminho(campo))) {
            Completar(formulario, preenchidos, campo, valor.utf8_string());
        }
    };
    texto("/codigo_fornecedor", ligacao.codigo);
    texto("/unidade", ligacao.unidade);
    texto("/descricao", ligacao.descricao);
    if (const std::optional<ClassCompra::Produto> produto = compra.DadosDoProduto(ligacao.produto)) {
        if (ligacao.descricao.empty()) {
            texto("/descricao", produto->nome);
        }
        if (ligacao.unidade.empty() && ligacao.fator.empty()) {
            texto("/unidade", produto->unidade);
        }
        texto("/gtin", produto->gtin);
        texto("/ncm", produto->ncm);
    }
    const wxString fator = ligacao.fator.empty() ? compra.FatorDaUnidade(ligacao.produto, Texto(formulario.LerTela(), "/unidade")) : ligacao.fator;
    if (!fator.empty()) {
        Completar(formulario, preenchidos, "/fator", Numero(fator));
    }
}

void FrameCadastroItensCompra::AoMudarItem(PanelJson& formulario, Preenchidos& preenchidos, const Caminho& campo)
{
    if (campo == Caminho("/produto")) {
        const wxString produto = Texto(formulario.LerTela(), "/produto/id");
        if (!produto.empty()) {
            const std::optional<ClassCompra::Ligacao> ligacao = compra.DoProduto(Texto(Formulario()->LerTela(), "/fornecedor/id"), produto);
            PorProduto(formulario, preenchidos, ligacao.value_or(ClassCompra::Ligacao{ produto, "", "", "", "" }));
        }
    }
    RecalcularItem(formulario, campo);
}

// O codigo, a unidade e o GTIN so dizem alguma coisa depois de inteiros.
void FrameCadastroItensCompra::AoSairDoItem(PanelJson& formulario, Preenchidos& preenchidos, const Caminho& campo)
{
    const Json item = formulario.LerTela();
    const wxString codigo = Texto(item, "/codigo_fornecedor"), unidade = Texto(item, "/unidade"), produto = Texto(item, "/produto/id");
    const bool do_codigo = campo == Caminho("/codigo_fornecedor") || campo == Caminho("/unidade");
    if ((!do_codigo && campo != Caminho("/gtin")) || TextoDoJson(item.at(campo)).empty()) {
        return;
    }
    std::optional<ClassCompra::Ligacao> ligacao = do_codigo ? compra.DoCodigo(Texto(Formulario()->LerTela(), "/fornecedor/id"), codigo, unidade) :
        produto.empty() ? compra.DoGTIN(Texto(item, "/gtin")) : std::nullopt;
    if (ligacao && !do_codigo && !unidade.empty()) { // a unidade e a da nota, e o fator dela e que vale
        ligacao->unidade.clear();
        ligacao->fator = compra.FatorDaUnidade(ligacao->produto, unidade);
    }
    if (ligacao) {
        if (produto != ligacao->produto && !Completar(formulario, preenchidos, "/produto", Lookup("/produto", ligacao->produto, true))) {
            return; // a pessoa escolheu outro produto
        }
        PorProduto(formulario, preenchidos, *ligacao);
    }
    else if (campo == Caminho("/unidade")) {
        const wxString fator = compra.FatorDaUnidade(produto, unidade);
        if (fator.empty() || !Completar(formulario, preenchidos, "/fator", Numero(fator))) {
            return;
        }
    }
    else {
        return;
    }
    RecalcularItem(formulario, Caminho("/produto"));
}

void FrameCadastroItensCompra::RecalcularItem(PanelJson& formulario, const Caminho& campo)
{
    Json item = formulario.LerTela();
    const Json digitado = item.at(campo);
    const Decimal quantidade = Decimal::DoJson(item.at("quantidade"));
    const auto por_total = [&] { // vale o que foi digitado por ultimo
        item["valor_unitario"] = quantidade.Sinal() > 0 && !TextoDoJson(item.at("valor_total")).empty() ?
            (Decimal::DoJson(item.at("valor_total")) / quantidade).Arredondar(CASAS_UNITARIO).Json() : Json();
    };
    if (campo == Caminho("/valor_total")) {
        por_total();
    }
    else if (campo == Caminho("/valor_unitario") || (campo == Caminho("/quantidade") && !TextoDoJson(item.at("valor_unitario")).empty())) {
        item["valor_total"] = nullptr; // e calculado de novo
    }
    else if (campo == Caminho("/quantidade")) {
        por_total();
    }
    CalcularItem(item, campo);
    item[campo] = digitado; // enquanto digita, o campo fica como esta
    formulario.PreencherTela(item);
}
