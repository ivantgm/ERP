#include "FrameCadastroCompra.h"
#include "ClassEfetivacaoCompra.h"
#include "ClassNotaFiscal.h"
#include "ClassUsuario.h"
#include "DateTextCtrl.h"
#include "FrameEfetivarCompra.h"
#include "FrameParcelas.h"
#include "FramePesquisaCompra.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/wupdlock.h>

using Json = FrameCadastroCompra::Json;
using Caminho = Json::json_pointer;

static const Caminho ITENS("/itens");
static const Caminho PARCELAS("/financeiro/parcelas");
static const int CASAS_UNITARIO = 10; // como na nota

FrameCadastroCompra::FrameCadastroCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "compra", database), compra(*database)
{
    m_btnEfetivar = AdicionarBotao("Efeti&var...", wxART_TICK_MARK, [this] { Efetivar(); });
    m_btnEstornar = AdicionarBotao("E&stornar...", wxART_UNDO, [this] { Estornar(); });
    m_btnEfetivar->Show(ClassUsuario(*database).Pode("efetivar_compra"));
    m_btnEstornar->Show(ClassUsuario(*database).Pode("estornar_compra"));
    SetSize(FromDIP(wxSize(1000, 760)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCompra::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCompra>(this, Database());
}

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Json NumeroDoTexto(const wxString& texto)
{
    Decimal numero;
    return Decimal::Ler(texto, numero) ? numero.Json() : Json();
}

void FrameCadastroCompra::Tentar(wxWindow* janela, const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, janela);
    }
}

Json FrameCadastroCompra::Lookup(const char* campo, const wxString& id, bool do_item)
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

// ---- A compra

void FrameCadastroCompra::AoIniciar(Json& registro)
{
    const DataSet empresas = Database()->Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    if (empresas.linhas.size() == 1) { // com uma so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_empresa", empresas.linhas[0][0] });
        Cadastro().PorColuna(registro, { "id_local", compra.LocalUnico(empresas.linhas[0][0]) });
    }
    plano_sugerido = compra.PlanoSugerido(wxString());
    Cadastro().PorColuna(registro, { "id_plano_contas", plano_sugerido });
}

void FrameCadastroCompra::AntesDeEditar(const Json& registro)
{
    compra.ConferirSituacao(Cadastro().Chave(registro), "alterada");
    plano_sugerido.clear(); // o que esta gravado foi escolhido
}

void FrameCadastroCompra::AoMudarModo(void)
{
    compra.Esquecer();
    PanelJson* formulario = Formulario(); // refeito a cada registro
    formulario->SetFuncoesItem({ [this](const Caminho& lista, Json& item) { PrepararItem(lista, item); },
        [this](const Caminho& lista, PanelJson& item) { AbrirItem(lista, item); } });
    formulario->AoMudar([this](const Caminho& campo) { Tentar(this, [&] { AoMudar(campo); }); });
    formulario->AdicionarBotao(PARCELAS, "&Gerar parcelas", wxART_EXECUTABLE_FILE, [this] { GerarParcelas(); });
    if (GetModo() == Modo::Consulta && TemRegistro()) {
        const bool efetivada = Texto(Registro(), "/situacao") == "E";
        m_btnEfetivar->Enable(!efetivada);
        m_btnEstornar->Enable(efetivada);
    }
}

void FrameCadastroCompra::AoMudar(const Caminho& campo)
{
    if (campo == Caminho("/chave")) {
        LerChave();
    }
    else if (campo == Caminho("/empresa")) {
        TrocarEmpresa();
    }
    else if (campo == Caminho("/fornecedor")) {
        SugerirPlano();
    }
    Recalcular(campo);
}

void FrameCadastroCompra::LerChave(void)
{
    const Json tela = Formulario()->LerTela();
    const std::optional<ClassCompra::Chave> chave = ClassCompra::LerChave(Texto(tela, "/chave"));
    if (!chave) {
        return; // no meio da digitacao
    }
    if (chave->modelo == "55" || chave->modelo == "65") { // outro e recusado ao gravar
        Formulario()->EscolherOpcao(Caminho("/modelo"), chave->modelo.utf8_string());
    }
    Formulario()->Preencher(Caminho("/serie"), chave->serie.utf8_string());
    Formulario()->Preencher(Caminho("/numero"), NumeroDoTexto(chave->numero));
    const wxString fornecedor = Texto(tela, "/fornecedor/id").empty() ? compra.FornecedorDoDocumento(chave->documento) : wxString();
    if (!fornecedor.empty()) {
        Formulario()->Preencher(Caminho("/fornecedor"), Lookup("/fornecedor", fornecedor));
        SugerirPlano();
    }
}

void FrameCadastroCompra::TrocarEmpresa(void)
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

void FrameCadastroCompra::SugerirPlano(void)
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

void FrameCadastroCompra::Recalcular(const Caminho& campo)
{
    const bool valor = !campo.empty() && campo.parent_pointer() == Caminho("/valores");
    if (!valor && campo != ITENS && campo != Caminho("/empresa")) {
        return;
    }
    Json tela = Formulario()->LerTela();
    if (valor) {
        try {
            Formulario()->LerCampo(campo);
        }
        catch (const ERPException&) {
            return; // no meio da digitacao
        }
        ClassCompra::MudouNaNota(tela, campo);
    }
    compra.Calcular(tela);
    Formulario()->AtualizarItens(ITENS, tela.at("itens"));
    Formulario()->PreencherTela(tela);
}

void FrameCadastroCompra::GerarParcelas(void)
{
    const Json tela = Formulario()->LerTela();
    if (tela.at("financeiro").at("gera_financeiro") != true) {
        throw ERPException(L"Marque antes Gera contas a pagar.");
    }
    const Decimal total = Decimal::DoJson(tela.at("valores").at("v_total"));
    if (total.Sinal() <= 0) {
        throw ERPException(L"Inclua antes os itens: as parcelas dividem o total da nota.");
    }
    const wxString condicao = Texto(tela, "/financeiro/condicao_pagamento/id");
    if (!condicao.empty()) {
        PelaCondicao(tela, total, condicao);
        return;
    }
    const wxString vencimento = Texto(tela, "/financeiro/primeiro_vencimento"), texto = Texto(tela, "/financeiro/quantidade_parcelas");
    if (vencimento.empty()) {
        throw CampoException(L"Preencha antes o primeiro vencimento.", "/financeiro/primeiro_vencimento");
    }
    long quantidade = 1;
    if (!texto.empty() && (!texto.ToLong(&quantidade) || quantidade < 1 || quantidade > ClassParcelas::MAXIMO)) {
        throw CampoException(wxString::Format(L"A quantidade de parcelas vai de 1 a %d.", +ClassParcelas::MAXIMO), "/financeiro/quantidade_parcelas");
    }
    if (!TrocarParcelas(tela)) {
        return;
    }
    FrameParcelas janela(this, total, vencimento, static_cast<int>(quantidade));
    UsarParcelas(janela);
}

void FrameCadastroCompra::PelaCondicao(const Json& tela, const Decimal& total, const wxString& id)
{
    const ClassParcelas::Condicao condicao = ClassParcelas::Ler(*Database(), id);
    if (!condicao.ativo || condicao.tipo == "V") {
        throw CampoException(condicao.ativo ? wxString(L"Esta condição de pagamento é só de venda. Escolha outra.") :
            wxString(L"Esta condição de pagamento não está ativa. Escolha outra."), "/financeiro/condicao_pagamento");
    }
    const bool emissao = !Texto(tela, "/data_emissao").empty();
    const wxString base = Texto(tela, emissao ? "/data_emissao" : "/data_entrada");
    if (base.empty()) {
        throw CampoException(L"Preencha antes a emissão: os vencimentos contam a partir dela.", "/data_emissao");
    }
    const std::vector<ClassParcelas::Parcela> parcelas = ClassParcelas::Gerar(total, base, condicao);
    if (!TrocarParcelas(tela)) {
        return;
    }
    wxDateTime dia;
    dia.ParseISODate(base);
    FrameParcelas janela(this, total, parcelas, wxString::Format(emissao ? L"%s, a partir da emissão, em %s" : L"%s, a partir da entrada, em %s",
        condicao.nome, DateTextCtrl::DataParaTexto(dia)));
    UsarParcelas(janela);
}

bool FrameCadastroCompra::TrocarParcelas(const Json& tela)
{
    return tela.at(PARCELAS).empty() || wxMessageBox(L"Deseja trocar as parcelas que já estão na lista?", L"Confirmação",
        wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES;
}

void FrameCadastroCompra::UsarParcelas(FrameParcelas& janela)
{
    if (janela.ShowModal() != wxID_OK) {
        return;
    }
    Json parcelas = Json::array();
    for (const ClassParcelas::Parcela& parcela : janela.Parcelas()) {
        Json item = Cadastro().NovoItem(PARCELAS);
        item["data_vencimento"] = parcela.vencimento.utf8_string();
        item["valor"] = parcela.valor.Json();
        parcelas.push_back(item);
    }
    Formulario()->TrocarItens(PARCELAS, parcelas);
}

// ---- Itens

void FrameCadastroCompra::PrepararItem(const Caminho& lista, Json& item) const
{
    if (lista == ITENS && GetModo() != Modo::Consulta && item.at("posicao").is_null()) { // novo
        item["atualiza_custo"] = compra.AtualizaCusto(Texto(Formulario()->LerTela(), "/empresa/id"));
    }
}

void FrameCadastroCompra::AbrirItem(const Caminho& lista, PanelJson& formulario)
{
    if (lista != ITENS) {
        return;
    }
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

bool FrameCadastroCompra::Completar(PanelJson& formulario, Preenchidos& preenchidos, const std::string& campo, const Json& valor)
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
void FrameCadastroCompra::PorProduto(PanelJson& formulario, Preenchidos& preenchidos, const ClassCompra::Ligacao& ligacao)
{
    const auto texto = [&](const char* campo, const wxString& valor) {
        if (!valor.empty()) {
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
        Completar(formulario, preenchidos, "/fator", NumeroDoTexto(fator));
    }
}

void FrameCadastroCompra::AoMudarItem(PanelJson& formulario, Preenchidos& preenchidos, const Caminho& campo)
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
void FrameCadastroCompra::AoSairDoItem(PanelJson& formulario, Preenchidos& preenchidos, const Caminho& campo)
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
        if (fator.empty() || !Completar(formulario, preenchidos, "/fator", NumeroDoTexto(fator))) {
            return;
        }
    }
    else {
        return;
    }
    RecalcularItem(formulario, Caminho("/produto"));
}

void FrameCadastroCompra::RecalcularItem(PanelJson& formulario, const Caminho& campo)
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
    else if (campo == Caminho("/custo_unitario")) {
        item["custo_digitado"] = !TextoDoJson(digitado).empty();
    }
    ClassCompra::MudouNoItem(item, campo);
    compra.CalcularItem(Formulario()->LerTela(), item);
    item[campo] = digitado; // enquanto digita, o campo fica como esta
    formulario.PreencherTela(item);
}

// ---- Gravar e excluir

void FrameCadastroCompra::AntesDeGravar(Json& registro)
{
    for (const char* campo : { "serie", "chave", "observacao" }) {
        registro[campo] = Texto(registro, (std::string("/") + campo).c_str()).utf8_string();
    }
    long long serie = 0;
    if (Texto(registro, "/serie").ToLongLong(&serie)) {
        registro["serie"] = std::to_string(serie); // 001 e 1 sao a mesma
    }
    for (Json& item : registro.at("itens")) {
        for (const char* campo : { "codigo_fornecedor", "unidade", "descricao", "gtin" }) {
            item[campo] = TextoDoJson(item.at(campo)).Strip(wxString::both).utf8_string();
        }
        for (Json& lote : item.at("lotes")) {
            lote["lote"] = TextoDoJson(lote.at("lote")).Strip(wxString::both).utf8_string();
        }
    }
    if (GetModo() == Modo::Edicao) {
        compra.ConferirSituacao(Cadastro().Chave(registro), "alterada"); // outra pessoa pode te-la efetivado
    }
    compra.Esquecer(); // as marcas da empresa podem ter mudado
    compra.Calcular(registro);
    compra.Conferir(registro);
    avisos = compra.Pendencias(registro);
    for (const wxString& aviso : compra.Avisos(registro)) {
        avisos.push_back(aviso);
    }
}

void FrameCadastroCompra::AoGravar(const Json& registro)
{
    compra.ConferirAberta(Cadastro().Chave(registro));
    compra.GravarLigacoes(registro);
}

void FrameCadastroCompra::Gravar(void)
{
    avisos.clear();
    FrameCadastro::Gravar();
    if (avisos.empty()) {
        return;
    }
    wxString mensagem = L"A compra foi gravada, mas confira antes de efetivar:";
    for (const wxString& aviso : avisos) {
        mensagem += "\n\n- " + aviso;
    }
    CallAfter([this, mensagem] { // depois de a tela voltar para a consulta
        wxMessageBox(mensagem, L"Atenção", wxOK | wxICON_WARNING, this);
    });
}

void FrameCadastroCompra::AntesDeExcluir(const Json& registro)
{
    compra.ConferirSituacao(Cadastro().Chave(registro), L"excluída");
}

void FrameCadastroCompra::AoExcluir(const Json& registro)
{
    compra.ConferirAberta(Cadastro().Chave(registro));
}

void FrameCadastroCompra::AntesDeRestaurar(const Json& registro)
{
    compra.ConferirRepetida(registro, true);
}

// ---- Efetivar e estornar

void FrameCadastroCompra::Efetivar(void)
{
    const wxString id = Cadastro().Chave(Registro());
    ClassEfetivacaoCompra efetivacao(*Database());
    ClassEfetivacaoCompra::Previa previa = efetivacao.Preparar(id);
    if (!previa.conflitos.empty()) {
        ClassEfetivacaoCompra::Escolhas escolhas;
        for (const ClassEfetivacaoCompra::Conflito& conflito : previa.conflitos) {
            const auto dia = [](const wxString& iso) { return DataNaTela(Json(iso.utf8_string())); };
            wxMessageDialog pergunta(this, wxString::Format(L"O lote \"%s\" de \"%s\" já está no cadastro, com outra validade.\n\nNo cadastro: %s\nNesta compra: %s\n\n"
                L"Qual é a certa? A escolhida fica no cadastro do lote.", conflito.lote, conflito.produto, dia(conflito.no_cadastro), dia(conflito.na_compra)),
                "Efetivar", wxYES_NO | wxCANCEL | wxICON_QUESTION);
            pergunta.SetYesNoCancelLabels("A do ca&dastro", "A desta co&mpra", "&Cancelar");
            const int resposta = pergunta.ShowModal();
            if (resposta == wxID_CANCEL) {
                return;
            }
            escolhas[conflito.chave] = resposta == wxID_NO;
        }
        previa = efetivacao.Preparar(id, escolhas);
    }
    if (FrameEfetivarCompra(this, Database(), previa).ShowModal() != wxID_OK) {
        return;
    }
    efetivacao.Efetivar(previa);
    Recarregar();
}

void FrameCadastroCompra::Estornar(void)
{
    const wxString id = Cadastro().Chave(Registro());
    ClassEfetivacaoCompra efetivacao(*Database());
    const wxString quem = efetivacao.Quem(id);
    if (wxMessageBox((quem.empty() ? wxString() : quem + "\n\n") + L"Deseja estornar esta compra?\n\nA mercadoria sai do estoque, as contas a pagar são excluídas e os preços dos "
        L"produtos voltam aos de antes. A compra volta a ficar em digitação.", "Estornar", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    const std::vector<wxString> restantes = efetivacao.Estornar(id);
    Recarregar();
    if (!restantes.empty()) {
        wxString mensagem = "A compra foi estornada.";
        for (const wxString& aviso : restantes) {
            mensagem += "\n\n- " + aviso;
        }
        wxMessageBox(mensagem, L"Atenção", wxOK | wxICON_WARNING, this);
    }
}
