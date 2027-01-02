#include "FrameCadastroDevolucaoCompra.h"
#include "ClassImportadorCompra.h"
#include "ClassMenu.h"
#include "ClassUsuario.h"
#include "FramePesquisaCompra.h"
#include "FramePesquisaDevolucaoCompra.h"
#include "Util.h"

using Json = FrameCadastroDevolucaoCompra::Json;
using Caminho = Json::json_pointer;

static const Caminho ITENS("/itens");
static const Caminho LOTES("/lotes");
static const Caminho ABATIMENTOS("/financeiro/abatimentos");

FrameCadastroDevolucaoCompra::FrameCadastroDevolucaoCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "devolucao_compra", database), devolucao(*database)
{
    m_btnNota = AdicionarBotao("Gerar n&ota...", wxART_NEW, [this] { GerarNota(); });
    m_btnEfetivar = AdicionarBotao("Efeti&var...", wxART_TICK_MARK, [this] { Efetivar(); });
    m_btnDesfazer = AdicionarBotao("De&sfazer...", wxART_UNDO, [this] { Desfazer(); });
    m_btnNota->Show(ClassUsuario(*database).Pode("notas_fiscais"));
    m_btnEfetivar->Show(ClassUsuario(*database).Pode("efetivar_devolucao_compra"));
    m_btnDesfazer->Show(ClassUsuario(*database).Pode("desfazer_devolucao_compra"));
    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        event.Skip();
        if (event.GetActive()) {
            CallAfter([this] { Atualizar(); });
        }
    });
    SetSize(FromDIP(wxSize(1100, 760)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroDevolucaoCompra::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaDevolucaoCompra>(this, Database());
}

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static wxString Dinheiro(const Json& valor)
{
    return "R$ " + FormatarNumero(Decimal::DoJson(valor).Texto(2), 2);
}

void FrameCadastroDevolucaoCompra::Avisar(wxWindow* janela, const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, janela);
    }
}

// ---- Comecar

void FrameCadastroDevolucaoCompra::Devolver(const wxString& compra)
{
    Tentar([&] {
        if (GetModo() != Modo::Consulta) {
            throw ERPException(L"A tela Devolução de compra está com outra devolução aberta para alterar. Grave ou cancele essa antes, e clique de novo em Devolver.");
        }
        Comecar(compra);
    });
}

void FrameCadastroDevolucaoCompra::Comecar(const wxString& compra)
{
    const wxString aberta = devolucao.EmDigitacao(compra);
    if (!aberta.empty()) {
        wxMessageDialog pergunta(this, wxString::Format(L"A compra %s já tem uma devolução em digitação, a %s.\n\nDeseja abrir essa ou começar outra?", compra, aberta),
            L"Devolução de compra", wxYES_NO | wxCANCEL | wxICON_QUESTION);
        pergunta.SetYesNoCancelLabels("&Abrir essa", L"Começar &outra", "&Cancelar");
        const int resposta = pergunta.ShowModal();
        if (resposta == wxID_CANCEL) {
            return;
        }
        if (resposta == wxID_YES) {
            Abrir(aberta);
            return;
        }
    }
    pronta = devolucao.Comecar(Cadastro(), compra);
    Incluir();
    pronta = nullptr;
}

void FrameCadastroDevolucaoCompra::EscolherCompra(void)
{
    FramePesquisaCompra pesquisa(this, Database());
    pesquisa.SetTitle(L"Escolher a compra que vai ser devolvida");
    pesquisa.Filtrar({ "situacao", "E" });
    if (pesquisa.ShowModal() == wxID_OK) {
        Comecar(pesquisa.Chave());
    }
}

void FrameCadastroDevolucaoCompra::JuntarCompra(void)
{
    Json tela = Formulario()->LerTela();
    const wxString fornecedor = Texto(tela, "/fornecedor/id");
    if (fornecedor.empty()) {
        EscolherCompra();
        return;
    }
    FramePesquisaCompra pesquisa(this, Database());
    pesquisa.SetTitle(L"Juntar outra compra de " + Texto(tela, "/fornecedor/nome"));
    pesquisa.FiltrarTodos({ { "situacao", "E" }, { "id_empresa", Texto(tela, "/empresa/id") }, { "id_fornecedor", fornecedor } });
    if (pesquisa.ShowModal() != wxID_OK) {
        return;
    }
    devolucao.Juntar(Cadastro(), tela, pesquisa.Chave());
    const bool digitado = abatimento_digitado; // trocar a lista avisa, como se a pessoa tivesse mudado
    Formulario()->TrocarItens(ITENS, tela.at(ITENS));
    Formulario()->TrocarItens(ABATIMENTOS, tela.at(ABATIMENTOS));
    abatimento_digitado = digitado;
    Trocar(nullptr);
}

void FrameCadastroDevolucaoCompra::AoIniciar(Json& registro)
{
    abatimento_digitado = false;
    if (!pronta.is_null()) {
        registro = pronta;
    }
}

void FrameCadastroDevolucaoCompra::AoLer(Json& registro)
{
    devolucao.Completar(Cadastro(), registro);
}

void FrameCadastroDevolucaoCompra::AntesDeEditar(const Json& registro)
{
    devolucao.ConferirSituacao(Cadastro().Chave(registro), "alterada");
}

void FrameCadastroDevolucaoCompra::AoMudarModo(void)
{
    PanelJson* formulario = Formulario(); // refeito a cada registro
    formulario->SetFuncoesItem({ nullptr, [this](const Caminho& lista, PanelJson& item) { AbrirItem(lista, item); } });
    formulario->AoMudar([this](const Caminho& campo) { Avisar(this, [&] { AoMudar(campo); }); });
    formulario->BloquearLista(ITENS);
    formulario->BloquearLista(ABATIMENTOS);
    if (GetModo() == Modo::Novo) {
        formulario->AdicionarBotao(ITENS, "Escol&her a compra...", wxART_FIND, [this] { EscolherCompra(); });
    }
    if (!DaNota()) {
        formulario->AdicionarBotao(ITENS, "&Juntar outra compra...", wxART_PLUS, [this] { JuntarCompra(); });
        formulario->AdicionarBotao(ITENS, "Devolver &tudo", wxART_TICK_MARK, [this] { Trocar([this](Json& tela) { devolucao.DevolverTudo(tela); }); });
        formulario->AdicionarBotao(ITENS, "&Zerar", wxART_DELETE, [this] { Trocar([this](Json& tela) { devolucao.Zerar(tela); }); });
    }
    formulario->AdicionarBotao(ABATIMENTOS, "Suge&rir", wxART_REDO, [this] {
        abatimento_digitado = false;
        Trocar(nullptr);
    });
    if (GetModo() == Modo::Edicao) {
        Json sugerida = Registro();
        devolucao.Distribuir(sugerida);
        abatimento_digitado = sugerida.at(ABATIMENTOS) != Registro().at(ABATIMENTOS);
    }
    if (GetModo() == Modo::Consulta && TemRegistro()) {
        const wxString situacao = Texto(Registro(), "/situacao");
        const bool tem_nota = !Texto(Registro(), "/id_nota_fiscal").empty();
        m_btnNota->SetLabel(tem_nota ? "Ver n&ota" : "Gerar n&ota...");
        m_btnNota->Enable(tem_nota || situacao == "D");
        m_btnEfetivar->Enable(situacao == "D" || situacao == "A");
        m_btnDesfazer->Enable(situacao == "N" || situacao == "E" || ClassNotaDevolucao(*Database()).Atrasada(Cadastro().Chave(Registro())));
    }
    if (GetModo() == Modo::Novo && pronta.is_null()) {
        CallAfter([this] { // depois de a tela mudar
            if (GetModo() == Modo::Novo && Texto(Formulario()->LerTela(), "/fornecedor/id").empty()) {
                Avisar(this, [this] { EscolherCompra(); });
            }
        });
    }
}

// Com a nota autorizada, as quantidades e os valores sao os que foram para a Sefaz.
bool FrameCadastroDevolucaoCompra::DaNota(void) const
{
    return GetModo() == Modo::Edicao && Texto(Registro(), "/situacao") == "A";
}

// ---- As contas, enquanto a pessoa digita

void FrameCadastroDevolucaoCompra::AoMudar(const Caminho& campo)
{
    if (campo == ABATIMENTOS) {
        abatimento_digitado = true;
    }
    if (campo == ITENS || campo == ABATIMENTOS || campo == Caminho("/financeiro/gera_financeiro")) {
        Trocar(nullptr);
    }
}

void FrameCadastroDevolucaoCompra::Trocar(const std::function<void(Json&)>& acao)
{
    Json tela = Formulario()->LerTela();
    if (acao) {
        acao(tela);
    }
    else {
        devolucao.Calcular(tela);
    }
    if (!abatimento_digitado) {
        devolucao.Distribuir(tela);
    }
    Formulario()->AtualizarItens(ITENS, tela.at(ITENS));
    Formulario()->AtualizarItens(ABATIMENTOS, tela.at(ABATIMENTOS));
    Formulario()->PreencherTela(tela);
}

void FrameCadastroDevolucaoCompra::AbrirItem(const Caminho& lista, PanelJson& formulario)
{
    if (lista != ITENS) {
        return;
    }
    formulario.BloquearLista(LOTES);
    if (DaNota()) {
        formulario.Bloquear(Caminho("/quantidade"));
    }
    if (Texto(formulario.LerTela(), "/pedido").empty()) {
        formulario.Bloquear(Caminho("/repor"));
    }
    if (GetModo() != Modo::Consulta) {
        formulario.AoMudar([this, &formulario](const Caminho& campo) { Avisar(&formulario, [&] { AoMudarItem(formulario, campo); }); });
    }
}

void FrameCadastroDevolucaoCompra::AoMudarItem(PanelJson& formulario, const Caminho& campo)
{
    Json item = formulario.LerTela();
    const Json digitado = item.at(campo);
    if (campo == Caminho("/local")) {
        devolucao.ListarLotes(item);
        devolucao.DividirLotes(item);
        // Trocar a lista avisa de novo, como se a pessoa tivesse mudado os lotes.
        const Json quantidade = item.at("quantidade");
        formulario.TrocarItens(LOTES, item.at("lotes"));
        item["quantidade"] = quantidade;
    }
    else if (campo == Caminho("/quantidade")) {
        devolucao.DividirLotes(item);
        formulario.AtualizarItens(LOTES, item.at("lotes"));
    }
    else if (campo == LOTES && !item.at("lotes").empty()) {
        Decimal soma;
        for (const Json& lote : item.at("lotes")) {
            soma += Decimal::DoJson(lote.at("quantidade"));
        }
        if (DaNota()) {
            return; // ao gravar, a soma e conferida
        }
        item["quantidade"] = soma.Json();
    }
    else {
        return;
    }
    if (!DaNota()) {
        devolucao.CalcularItem(item);
    }
    if (campo == Caminho("/quantidade")) {
        item[campo] = digitado; // enquanto digita, o campo fica como esta
    }
    formulario.PreencherTela(item);
}

// ---- Gravar e excluir

void FrameCadastroDevolucaoCompra::AntesDeGravar(Json& registro)
{
    registro["motivo"] = Texto(registro, "/motivo").utf8_string();
    if (GetModo() == Modo::Edicao) {
        devolucao.ConferirSituacao(Cadastro().Chave(registro), "alterada"); // outra pessoa pode te-la efetivado
    }
    if (DaNota()) {
        registro["falha"] = ""; // ao efetivar, diz de novo
    }
    devolucao.Calcular(registro);
    devolucao.Enxugar(registro);
    devolucao.Conferir(registro);
}

void FrameCadastroDevolucaoCompra::AoGravar(const Json& registro)
{
    devolucao.ConferirSituacao(Cadastro().Chave(registro), "alterada");
}

void FrameCadastroDevolucaoCompra::AntesDeExcluir(const Json& registro)
{
    devolucao.ConferirSituacao(Cadastro().Chave(registro), L"excluída");
}

void FrameCadastroDevolucaoCompra::AoExcluir(const Json& registro)
{
    devolucao.ConferirSituacao(Cadastro().Chave(registro), L"excluída");
}

// ---- Efetivar e desfazer

static wxString Resumo(const ClassDevolucaoCompra::Previa& previa)
{
    const Json& financeiro = previa.devolucao.at("financeiro");
    wxString texto = L"Devolução a " + Texto(previa.devolucao, "/fornecedor/nome") + ", no valor de " + Dinheiro(previa.devolucao.at("valores").at("v_total")) + ".\n\n- ";
    texto += previa.movimentos == 0 ? wxString(L"Nada sai do estoque.") : previa.movimentos == 1 ? wxString(L"1 saída no estoque.") :
        wxString::Format(L"%zu saídas no estoque.", previa.movimentos);
    if (financeiro.at("gera_financeiro") == true) {
        const size_t parcelas = financeiro.at("abatimentos").size();
        texto += "\n- " + (parcelas == 0 ? wxString(L"Nenhuma parcela da compra é abatida.") : wxString::Format(parcelas == 1 ? L"%s abatidos de %zu parcela da compra." :
            L"%s abatidos de %zu parcelas da compra.", Dinheiro(financeiro.at("v_abatido")), parcelas));
        if (Decimal::DoJson(financeiro.at("v_receber")).Sinal() > 0) {
            texto += "\n- " + Dinheiro(financeiro.at("v_receber")) + " em uma conta a receber do fornecedor.";
        }
    }
    if (!previa.avisos.empty()) {
        texto += L"\n\nAtenção:";
        for (const wxString& aviso : previa.avisos) {
            texto += "\n- " + aviso;
        }
    }
    return texto;
}

void FrameCadastroDevolucaoCompra::Efetivar(void)
{
    const wxString id = Cadastro().Chave(Registro());
    const ClassDevolucaoCompra::Previa previa = devolucao.Preparar(id);
    wxMessageDialog pergunta(this, Resumo(previa) + L"\n\nDeseja efetivar?", L"Efetivar a devolução " + id, wxYES_NO | wxICON_QUESTION);
    pergunta.SetYesNoLabels("&Efetivar", "&Cancelar");
    if (pergunta.ShowModal() != wxID_YES) {
        return;
    }
    devolucao.Efetivar(previa);
    Recarregar();
}

void FrameCadastroDevolucaoCompra::GerarNota(void)
{
    const wxString existente = Texto(Registro(), "/id_nota_fiscal");
    if (!existente.empty()) {
        VerNota(existente);
        return;
    }
    const wxString id = Cadastro().Chave(Registro());
    devolucao.ConferirSituacao(id, "emitida");
    ClassNotaDevolucao regras(*Database());
    for (const ClassNotaDevolucao::Falta& falta : regras.FaltaXML(id)) {
        if (!PedirXML(regras, falta)) {
            return;
        }
    }
    const wxString nota = regras.Gerar(id);
    Recarregar();
    VerNota(nota);
}

bool FrameCadastroDevolucaoCompra::PedirXML(ClassNotaDevolucao& regras, const ClassNotaDevolucao::Falta& falta)
{
    wxMessageDialog pergunta(this, wxString::Format(L"A compra %s foi digitada à mão, e os impostos da nota de devolução vêm do XML da nota %s, de %s.\n\nEla não está no manifesto com o XML. Se você tem "
        L"o arquivo, escolha agora. Se não, baixe a nota em Operações > Fiscais > Manifesto do destinatário, ou peça ao fornecedor.", falta.compra, falta.nota, falta.fornecedor), "Gerar nota", wxOK | wxCANCEL | wxICON_INFORMATION);
    pergunta.SetOKCancelLabels("&Escolher o arquivo", "&Cancelar");
    if (pergunta.ShowModal() != wxID_OK) {
        return false;
    }
    wxFileDialog arquivo(this, L"XML da nota " + falta.nota, wxEmptyString, wxEmptyString, "Arquivo XML (*.xml)|*.xml;*.XML|Todos os arquivos|*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (arquivo.ShowModal() != wxID_OK) {
        return false;
    }
    regras.GuardarXML(falta.compra, DeHexadecimal(LerArquivoHex(arquivo.GetPath(), ClassImportadorCompra::MAXIMO_XML)));
    return true;
}

void FrameCadastroDevolucaoCompra::VerNota(const wxString& nota)
{
    wxCommandEvent abrir(wxEVT_MENU, ID_NotasFiscais);
    abrir.SetString(nota);
    GetParent()->GetEventHandler()->ProcessEvent(abrir);
}

void FrameCadastroDevolucaoCompra::Atualizar(void)
{
    if (GetModo() != Modo::Consulta || !TemRegistro()) {
        return;
    }
    Avisar(this, [this] {
        if (devolucao.Mudou(Registro())) {
            Recarregar();
        }
    });
}

void FrameCadastroDevolucaoCompra::Desfazer(void)
{
    const wxString id = Cadastro().Chave(Registro()), quem = devolucao.Quem(id);
    ClassNotaDevolucao nota(*Database());
    if (nota.Atrasada(id)) {
        nota.NotaCancelada(Texto(Registro(), "/id_nota_fiscal"));
        Recarregar();
        return;
    }
    if (Texto(Registro(), "/situacao") == "N") {
        if (wxMessageBox(L"Deseja excluir o rascunho da nota desta devolução?\n\nA devolução volta a ficar em digitação, e pode ser mudada. Depois, gere a nota de novo.", "Desfazer",
                wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
            const bool livre = nota.Descartar(id);
            Recarregar();
            if (!livre) {
                wxMessageBox(L"O rascunho foi excluído, mas ele estava no lugar de uma nota que ficou sem resposta da Sefaz. A devolução fica com essa nota até o ERP saber se ela foi autorizada: "
                    L"clique em Ver nota e, lá, em Emitir, para consultar.", "Desfazer", wxOK | wxICON_INFORMATION, this);
            }
        }
        return;
    }
    devolucao.ConferirDesfazer(id); // antes de perguntar
    if (wxMessageBox((quem.empty() ? wxString() : quem + "\n\n") + L"Deseja desfazer esta devolução?\n\nA mercadoria volta ao estoque, as parcelas abatidas voltam ao valor de antes "
            L"e a conta a receber é excluída. O que o fornecedor ia repor deixa de faltar no pedido de compra. A devolução volta a ficar em digitação.", "Desfazer", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    devolucao.Desfazer(id);
    Recarregar();
}
