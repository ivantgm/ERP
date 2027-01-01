#include "FrameCadastroCompra.h"
#include "ClassConferenciaCompra.h"
#include "ClassEfetivacaoCompra.h"
#include "ClassNotaFiscal.h"
#include "ClassManifesto.h"
#include "ClassMenu.h"
#include "ClassUsuario.h"
#include "CadastrosLookup.h"
#include "DateTextCtrl.h"
#include "FrameCadastroFornecedor.h"
#include "FrameCadastroProduto.h"
#include "FrameDiferencasCompra.h"
#include "FrameEfetivarCompra.h"
#include "FrameEspera.h"
#include "FrameParcelas.h"
#include "FramePesquisaCompra.h"
#include "FramePesquisaNotaCompra.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/filedlg.h>
#include <wx/wupdlock.h>

using Json = FrameCadastroCompra::Json;
using Caminho = Json::json_pointer;

static const Caminho ITENS("/itens");
static const Caminho PARCELAS("/financeiro/parcelas");
static const wxString LIBERAR = L"Li&berar para conferência...";
static const int CASAS_UNITARIO = 10; // como na nota
static const size_t MAXIMO_XML = 10 * 1024 * 1024;

FrameCadastroCompra::FrameCadastroCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "compra", database), compra(*database)
{
    AdicionarBotao("&Importar nota...", wxART_GO_DOWN, [this] { EscolherNota(); }, true);
    m_btnConferencia = AdicionarBotao(LIBERAR, wxART_LIST_VIEW, [this] { Conferencia(); });
    m_btnEfetivar = AdicionarBotao("Efeti&var...", wxART_TICK_MARK, [this] { Efetivar(); });
    m_btnEstornar = AdicionarBotao("E&stornar...", wxART_UNDO, [this] { Estornar(); });
    m_btnDevolver = AdicionarBotao("Devolve&r...", wxART_GO_BACK, [this] { Devolver(); });
    m_btnEfetivar->Show(ClassUsuario(*database).Pode("efetivar_compra"));
    m_btnEstornar->Show(ClassUsuario(*database).Pode("estornar_compra"));
    m_btnDevolver->Show(ClassUsuario(*database).Pode("devolucao_compra"));
    m_avisoNota = new wxInfoBar(PainelCliente()->GetParent());
    PainelCliente()->GetParent()->GetSizer()->Insert(1, m_avisoNota, 0, wxEXPAND);
    SetSize(FromDIP(wxSize(1200, 760)));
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
    perguntados.clear();
    if (!importada.is_null()) {
        registro = importada;
        plano_sugerido.clear();
        return;
    }
    nota.reset();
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
    nota = ClassImportadorCompra::DaCompra(*Database(), Cadastro().Chave(registro));
    perguntados.clear();
}

void FrameCadastroCompra::AoMudarModo(void)
{
    compra.Esquecer();
    PanelJson* formulario = Formulario(); // refeito a cada registro
    formulario->SetFuncoesItem({ [this](const Caminho& lista, Json& item) { PrepararItem(lista, item); },
        [this](const Caminho& lista, PanelJson& item) { AbrirItem(lista, item); } });
    formulario->AoMudar([this](const Caminho& campo) { Tentar(this, [&] { AoMudar(campo); }); });
    if (nota && GetModo() != Modo::Consulta) {
        TravarNota();
    }
    formulario->AdicionarBotao(PARCELAS, "&Gerar parcelas", wxART_EXECUTABLE_FILE, [this] { GerarParcelas(); });
    if (GetModo() == Modo::Consulta && TemRegistro()) {
        const wxString situacao = Texto(Registro(), "/situacao");
        m_btnEfetivar->Enable(situacao == "D" || situacao == "F");
        m_btnEstornar->Enable(situacao == "E");
        m_btnDevolver->Enable(situacao == "E");
        m_btnConferencia->SetLabel(situacao == "D" ? LIBERAR : wxString(L"C&onferência..."));
        m_btnConferencia->Enable(situacao != "E" || !ClassConferenciaCompra(*Database()).Quem(Cadastro().Chave(Registro())).empty());
        m_btnConferencia->GetParent()->Layout();
    }
    const ClassManifesto::DaCompra da_sefaz = GetModo() != Modo::Novo && TemRegistro() ?
        ClassManifesto::LerDaCompra(*Database(), Cadastro().Chave(Registro())) : ClassManifesto::DaCompra();
    if (da_sefaz.cancelada) {
        m_avisoNota->ShowMessage(da_sefaz.Aviso() + (Texto(Registro(), "/situacao") == "E" ? wxString(L" A compra já está efetivada: se a mercadoria não ficou, estorne.") :
            wxString(L" Fale com ele antes de efetivar.")), wxICON_WARNING);
    }
    else if (m_avisoNota->IsShown()) {
        m_avisoNota->Dismiss();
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
    if (nota && campo == ITENS) {
        nota->CompletarIguais(Cadastro(), tela.at(ITENS));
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
    if (nota && GetModo() != Modo::Consulta) {
        std::set<std::string> livres = { "/produto", "/fator", "/local", "/custo_unitario", "/atualiza_custo" };
        if (!nota->Bate()) {
            livres.insert({ "/valor_unitario", "/valor_total", "/desconto", "/frete", "/seguro", "/outras", "/impostos" });
        }
        Travar(formulario, Cadastro().Estrutura().at("campos").at("itens"), livres);
        const Json item = formulario.LerTela();
        const size_t indice = item.at("posicao").get<size_t>() - 1;
        const auto lotes = std::make_shared<LotesDoItem>(LotesDoItem{ item.at("lotes"), Decimal::DoJson(item.at("fator")) });
        formulario.AoMudar([this, &formulario, preenchidos, lotes, indice](const Caminho& campo) {
            Tentar(&formulario, [&] {
                const wxString produto = Texto(formulario.LerTela(), "/produto/id");
                if (campo == Caminho("/produto") && !produto.empty()) { // o fator era do outro
                    formulario.Preencher(Caminho("/fator"), nota->Fator(indice, produto).Json());
                }
                RecalcularItem(formulario, campo);
                AcertarLotes(formulario, indice, *lotes, campo);
                if (campo == Caminho("/produto")) {
                    LigarControle(Json::array({ formulario.LerTela() }), &formulario);
                }
            });
        });
        return;
    }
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

// ---- Nota importada

void FrameCadastroCompra::EscolherNota(void)
{
    if (ClassUsuario(*Database()).Pode("manifesto")) {
        wxMessageDialog pergunta(this, L"De onde vem a nota?\n\nO manifesto tem as notas que o ERP já baixou da Sefaz. O arquivo é o XML que o fornecedor mandou.",
            "Importar nota", wxYES_NO | wxCANCEL | wxICON_QUESTION);
        pergunta.SetYesNoCancelLabels("Do &manifesto", "De um &arquivo", "&Cancelar");
        const int resposta = pergunta.ShowModal();
        if (resposta == wxID_CANCEL) {
            return;
        }
        if (resposta == wxID_YES) {
            FramePesquisaNotaCompra pesquisa(this, Database());
            if (pesquisa.ShowModal() == wxID_OK) {
                Importar(ClassManifesto::LerXML(*Database(), pesquisa.Chave()).xml);
            }
            return;
        }
    }
    wxFileDialog dialogo(this, L"Importar o XML da nota", wxEmptyString, wxEmptyString, "Arquivo XML (*.xml)|*.xml;*.XML|Todos os arquivos|*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialogo.ShowModal() == wxID_OK) {
        Importar(DeHexadecimal(LerArquivoHex(dialogo.GetPath(), MAXIMO_XML)));
    }
}

void FrameCadastroCompra::DarEntrada(const wxString& id)
{
    FrameCadastro::Tentar([&] {
        if (GetModo() != Modo::Consulta) {
            throw ERPException(L"A tela Entrada de compra está com outra compra aberta para alterar. Grave ou cancele essa antes, e clique de novo em Dar entrada.");
        }
        const DataSet existente = Database()->Execute("SELECT c.id FROM manifesto m JOIN compra c ON c.chave = m.chave WHERE c.u_delete IS NULL AND m.id = " +
            Database()->Escapar(id) + " ORDER BY c.id LIMIT 1");
        if (!existente.linhas.empty()) {
            Abrir(existente.linhas[0][0]);
            wxMessageBox(L"Esta nota já tem entrada: é a compra " + existente.linhas[0][0] + L", que está na tela.", "Dar entrada", wxOK | wxICON_INFORMATION, this);
            return;
        }
        Importar(ClassManifesto::LerXML(*Database(), id).xml);
    });
}

void FrameCadastroCompra::Importar(const std::string& xml)
{
    auto nova = std::make_unique<ClassImportadorCompra>(*Database(), xml);
    nova->Conferir();
    if (nova->Homologacao() && wxMessageBox(wxString::Format(L"A %s, foi emitida em homologação: é um teste, sem valor fiscal.\n\nDeseja importar mesmo assim?",
            nova->Nome()), "Importar nota", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    wxString fornecedor = nova->Fornecedor();
    if (fornecedor.empty()) {
        fornecedor = CadastrarFornecedor(*nova);
        if (fornecedor.empty()) {
            return;
        }
        nova->Conferir(); // ela pode estar digitada, sem a chave, em uma compra dele
    }
    compra.Esquecer();
    Json pronta = Cadastro().Novo();
    nova->Preencher(Cadastro(), pronta, fornecedor);
    nota = std::move(nova);
    importada = pronta;
    Incluir();
    importada = nullptr;
    LigarControle(pronta.at(ITENS), this);
    MostrarFaltas();
}

void FrameCadastroCompra::ConferirAcesso(const wxString& tabela) const
{
    if (!ClassUsuario(*Database()).Pode(ProcurarCadastroLookup(tabela).menu)) {
        throw ERPException(wxString::Format(L"Seu usuário não tem acesso ao cadastro de %s, e este ainda não está cadastrado. Peça a quem tem.",
            tabela == "produto" ? wxString("produtos") : wxString("fornecedores")));
    }
}

wxString FrameCadastroCompra::CadastrarFornecedor(const ClassImportadorCompra& importador)
{
    ConferirAcesso("fornecedor");
    if (wxMessageBox(wxString::Format(L"O fornecedor da %s, ainda não tem cadastro.\n\nDeseja cadastrar agora? A tela abre com os dados da nota, só para você conferir e gravar.",
            importador.Nome()), "Importar nota", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
        return wxString();
    }
    FrameCadastroFornecedor* tela = new FrameCadastroFornecedor(this, Database());
    tela->SetPreencher([&](Json& registro) { importador.PreencherFornecedor(registro); });
    const wxString fornecedor = tela->ShowModalNovo();
    if (!fornecedor.empty() && !importador.EhDoFornecedor(fornecedor)) {
        throw ERPException(L"O fornecedor que você gravou não tem o CNPJ da nota. Importe de novo, e use os dados que já vêm preenchidos.");
    }
    return fornecedor;
}

void FrameCadastroCompra::MostrarFaltas(void)
{
    const Json tela = Formulario()->LerTela();
    std::vector<wxString> faltas = nota->Avisos();
    for (const wxString& falta : compra.Pendencias(tela)) {
        faltas.push_back(falta);
    }
    if (faltas.empty()) {
        return;
    }
    static const size_t MAXIMO = 12; // para a mensagem caber na tela
    wxString mensagem = wxString::Format(L"A %s, está na tela. Confira e complete:", nota->Nome());
    for (size_t i = 0; i < faltas.size() && i < MAXIMO; i++) {
        mensagem += "\n\n- " + faltas[i];
    }
    if (faltas.size() > MAXIMO) {
        mensagem += wxString::Format(L"\n\nE mais %zu avisos. Eles aparecem de novo ao gravar.", faltas.size() - MAXIMO);
    }
    wxMessageBox(mensagem, "Importar nota", wxOK | wxICON_INFORMATION, this);
}

// Trava todos os campos, menos os livres e o que esta dentro deles.
void FrameCadastroCompra::Travar(PanelJson& formulario, const Json& estrutura, const std::set<std::string>& livres)
{
    const std::function<void(const Json&, const std::string&)> travar = [&](const Json& no, const std::string& pasta) {
        for (const auto& campo : no.at("campos").items()) {
            const std::string caminho = pasta + "/" + campo.key();
            if (livres.count(caminho) > 0) {
                continue;
            }
            formulario.Bloquear(Caminho(caminho));
            if (campo.value().value("tipo", "") == "objeto" && !campo.value().contains("banco")) { // um grupo, e nao um lookup
                travar(campo.value(), caminho);
            }
        }
    };
    travar(estrutura, "");
}

void FrameCadastroCompra::TravarNota(void)
{
    std::set<std::string> livres = { "/data_entrada", "/local", "/observacao", "/valores/frete_a_parte", "/financeiro" };
    if (!nota->Bate()) {
        livres.insert("/valores");
    }
    Travar(*Formulario(), Cadastro().Estrutura(), livres);
    Formulario()->BloquearLista(ITENS);
    Formulario()->AdicionarBotao(ITENS, "Cadastrar &produto", wxART_NEW, [this] { CadastrarProduto(); });
}

void FrameCadastroCompra::CadastrarProduto(void)
{
    const int indice = Formulario()->ItemAtual(ITENS);
    if (indice < 0) {
        return;
    }
    Json itens = Formulario()->LerTela().at(ITENS);
    if (!Texto(itens[indice], "/produto/id").empty()) {
        throw ERPException(L"Este item já tem o produto. Para trocar, use Editar.");
    }
    ConferirAcesso("produto");
    FrameCadastroProduto* tela = new FrameCadastroProduto(this, Database());
    tela->SetPreencher([&](Json& registro) { nota->PreencherProduto(registro, indice); });
    const wxString produto = tela->ShowModalNovo();
    if (!produto.empty()) {
        nota->PorProduto(Cadastro(), itens[indice], indice, produto);
        Formulario()->AtualizarItens(ITENS, itens);
        Recalcular(ITENS);
    }
}

void FrameCadastroCompra::LigarControle(const Json& itens, wxWindow* janela)
{
    std::vector<ClassImportadorCompra::SemControle> produtos;
    wxString nomes;
    for (const ClassImportadorCompra::SemControle& produto : nota->ProdutosSemControle(itens)) {
        if (perguntados.insert(produto.produto).second) {
            produtos.push_back(produto);
            nomes += "\n- " + produto.nome;
        }
    }
    if (produtos.empty() || !ClassUsuario(*Database()).Pode(ProcurarCadastroLookup("produto").menu)) {
        return;
    }
    if (wxMessageBox((produtos.size() == 1 ? wxString(L"A nota traz o lote deste produto, mas ele está sem controle de lote no cadastro:") :
            wxString(L"A nota traz o lote destes produtos, mas eles estão sem controle de lote no cadastro:")) + "\n" + nomes +
            L"\n\nDeseja ligar o controle? O estoque passa a ser separado por lote. Sem ele, os lotes ficam guardados só nesta compra.",
            "Controle de lote", wxYES_NO | wxICON_QUESTION, janela) == wxYES) {
        nota->LigarControle(produtos);
    }
}

// Os lotes ficam na unidade do produto, e mudam junto com o fator.
void FrameCadastroCompra::AcertarLotes(PanelJson& formulario, size_t indice, LotesDoItem& lotes, const Caminho& campo)
{
    const Json tela = formulario.LerTela();
    const Decimal fator = Decimal::DoJson(tela.at("fator"));
    if (campo == Caminho("/lotes")) {
        if (!lotes.trocando && fator > 0) { // a pessoa mexeu
            lotes.lotes = tela.at("lotes");
            lotes.fator = fator;
        }
        return;
    }
    if ((campo != Caminho("/fator") && campo != Caminho("/produto")) || fator.Sinal() <= 0) {
        return;
    }
    const Json novos = nota->Lotes(indice, lotes.lotes, lotes.fator, fator);
    if (novos != tela.at("lotes")) {
        lotes.trocando = true;
        formulario.TrocarItens(Caminho("/lotes"), novos);
        lotes.trocando = false;
    }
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
    if (nota && GetModo() == Modo::Novo) {
        nota->GravarXML(Cadastro().Chave(registro));
    }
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

// ---- Conferencia

void FrameCadastroCompra::Conferencia(void)
{
    const wxString id = Cadastro().Chave(Registro());
    const DataSet dados = Database()->Execute("SELECT situacao FROM compra WHERE id = " + Database()->Escapar(id)); // pode ter mudado em outra tela
    const wxString situacao = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    ClassConferenciaCompra conferencia(*Database());
    if (situacao == "D") {
        Liberar(id);
    }
    else if (situacao == "C") {
        const size_t leituras = conferencia.QuantasLeituras(id);
        if (wxMessageBox(conferencia.Quem(id) + "\n" + (leituras == 0 ? wxString(L"Nada foi contado ainda.") : leituras == 1 ? wxString("Tem 1 leitura gravada.") :
                wxString::Format("Tem %zu leituras gravadas.", leituras)) + L"\n\nA contagem é feita em Operações > Compras > Conferência de compras.\n\n"
                L"Deseja tirar a compra da conferência e voltar para digitação? A contagem fica guardada.", L"Conferência",
                wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
            conferencia.Voltar(id);
        }
    }
    else {
        FrameDiferencasCompra(this, Database(), id, true).ShowModal();
    }
    Recarregar();
}

void FrameCadastroCompra::Liberar(const wxString& id)
{
    ClassConferenciaCompra conferencia(*Database());
    const size_t leituras = conferencia.QuantasLeituras(id);
    bool aproveitar = false;
    if (leituras > 0) {
        wxMessageDialog pergunta(this, wxString::Format(leituras == 1 ? L"Esta compra já tem %zu leitura, de uma conferência anterior.\n\nDeseja aproveitar?" :
            L"Esta compra já tem %zu leituras, de uma conferência anterior.\n\nDeseja aproveitar?", leituras), L"Liberar para conferência", wxYES_NO | wxCANCEL | wxICON_QUESTION);
        pergunta.SetYesNoCancelLabels("&Aproveitar", L"C&ontar do zero", "&Cancelar");
        const int resposta = pergunta.ShowModal();
        if (resposta == wxID_CANCEL) {
            return;
        }
        aproveitar = resposta == wxID_YES;
    }
    else if (wxMessageBox(L"A compra vai aparecer em Operações > Compras > Conferência de compras, para alguém contar o que chegou. Até lá, ela não pode ser alterada nem efetivada.\n\n"
            L"Deseja liberar?", L"Liberar para conferência", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    conferencia.Liberar(id, aproveitar);
}

// ---- Efetivar e estornar

void FrameCadastroCompra::Efetivar(void)
{
    const wxString id = Cadastro().Chave(Registro());
    if (Texto(Registro(), "/situacao") == "F") {
        FrameDiferencasCompra conferencia(this, Database(), id, true);
        if (!conferencia.Resolvidas()) {
            if (conferencia.ShowModal() == wxID_OK) {
                Recarregar();
                return;
            }
            if (!conferencia.Resolvidas()) {
                return;
            }
        }
    }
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
    Confirmar(id);
}

// A compra ja esta gravada: o que falhar aqui nao a desfaz.
void FrameCadastroCompra::Confirmar(const wxString& id)
{
    const ClassManifesto::DaCompra da_sefaz = ClassManifesto::LerDaCompra(*Database(), id);
    if (!da_sefaz.confirmavel || !ClassUsuario(*Database()).Pode("manifestar_nota")) {
        return;
    }
    wxString detalhes;
    if (da_sefaz.manifestacao == ClassManifesto::NAO_REALIZADA || da_sefaz.manifestacao == ClassManifesto::DESCONHECIMENTO) {
        detalhes += L"\n\nHoje ela está na Sefaz com \"" + ClassManifesto::Nome(da_sefaz.manifestacao) + L"\", e a confirmação fica no lugar.";
    }
    if (!da_sefaz.prazo.empty()) {
        detalhes += (da_sefaz.prazo < wxDateTime::Today().FormatISODate() ? wxString(L"\n\nA Sefaz pode recusar: o prazo acabou em ") :
            wxString(L"\n\nO prazo da Sefaz vai até ")) + DataNaTela(Json(da_sefaz.prazo.utf8_string())) + ".";
    }
    wxMessageDialog pergunta(this, L"A compra foi efetivada.\n\nDeseja confirmar a operação da " + da_sefaz.nome + L" na Sefaz agora?\n\nConfirme só se a mercadoria "
        L"chegou. Depois disso, o fornecedor não consegue mais cancelar a nota, e estornar a compra não desfaz a confirmação." + detalhes,
        L"Confirmação da operação", wxYES_NO | wxICON_QUESTION);
    pergunta.SetYesNoLabels("&Confirmar", L"&Agora não");
    if (pergunta.ShowModal() != wxID_YES) {
        return;
    }
    ClassManifesto::Resultado resultado;
    try {
        const ClassSefaz::Executor esperar = [this](const std::function<void(void)>& tarefa) { FrameEspera::Esperar(this, "Esperando a resposta da Sefaz...", tarefa); };
        resultado = ClassManifesto(*Database(), esperar).Manifestar({ da_sefaz.id }, ClassManifesto::CONFIRMACAO);
    }
    catch (const ERPException& e) {
        resultado.mensagem = e.Mensagem();
    }
    if (!resultado.ok) {
        resultado.mensagem = L"A compra está efetivada, mas a confirmação não foi registrada.\n\n" + resultado.mensagem +
            L"\n\nVocê pode confirmar depois em Operações > Fiscais > Manifesto do destinatário, no botão Manifestar.";
    }
    wxMessageBox(resultado.mensagem, L"Confirmação da operação", wxOK | (resultado.ok ? wxICON_INFORMATION : wxICON_WARNING), this);
}

// A tela Devolucao de compra abre, pela janela principal, com os itens desta.
void FrameCadastroCompra::Devolver(void)
{
    wxCommandEvent abrir(wxEVT_MENU, ID_DevolucaoCompra);
    abrir.SetString(Cadastro().Chave(Registro()));
    GetParent()->GetEventHandler()->ProcessEvent(abrir);
}

void FrameCadastroCompra::Estornar(void)
{
    const wxString id = Cadastro().Chave(Registro());
    ClassEfetivacaoCompra efetivacao(*Database());
    const wxString quem = efetivacao.Quem(id);
    if (wxMessageBox((quem.empty() ? wxString() : quem + "\n\n") + L"Deseja estornar esta compra?\n\nA mercadoria sai do estoque, as contas a pagar são excluídas e os preços dos "
        L"produtos voltam aos de antes. A compra volta a ficar " + (ClassConferenciaCompra(*Database()).Quem(id).empty() ? wxString(L"em digitação.") : wxString("conferida.")), "Estornar", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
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
