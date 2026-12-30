#include "FrameManifesto.h"
#include "ClassDanfe.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"
#include "FrameComunicacao.h"
#include "FrameEspera.h"
#include "FrameImpressao.h"
#include "FrameTexto.h"
#include "PanelJson.h"
#include "Util.h"
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>

enum { ID_Ciencia = wxID_HIGHEST + 1, ID_Confirmacao, ID_NaoRealizada, ID_Desconhecimento, ID_SalvarXML, ID_Comunicacao };

// Manifestacao de cada opcao do filtro, depois da primeira, que e Todas.
static const std::pair<const char*, const wchar_t*> FILTROS[] = { { "0", L"Sem manifestação" }, { ClassManifesto::CIENCIA, L"Com ciência" },
    { ClassManifesto::CONFIRMACAO, L"Confirmadas" }, { ClassManifesto::NAO_REALIZADA, L"Não realizadas" },
    { ClassManifesto::DESCONHECIMENTO, L"Desconhecidas" } };

// Uma nota do manifesto, so para ver.
class FrameManifestoNota : public FrameBasico<wxDialog>
{
public:
    FrameManifestoNota(wxWindow* parent, const wxString& titulo, const PanelJson::Json& nota, const PanelJson::Json& estrutura, const wxString& registro)
        : FrameBasico(parent, wxID_ANY, titulo, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX)
    {
        PanelJson::FuncoesLookup lookups; // a empresa aparece como nos cadastros, mas nada pode ser escolhido
        lookups.ler = [](const PanelJson::Json&, const std::string&, const wxString&) { return PanelJson::Json(); };
        lookups.pesquisar = [](wxWindow*, const PanelJson::Json&, const wxString&, bool, PanelJson::Json&) { return false; };
        lookups.cadastrar = [](wxWindow*, const PanelJson::Json&, PanelJson::Json&) { return false; };
        PanelJson* formulario = new PanelJson(this, titulo, nota, estrutura, lookups);
        formulario->SetRegistro(registro);
        formulario->PermitirEdicao(false);
        wxButton* fechar = new wxButton(this, wxID_CANCEL, "&Fechar");
        wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
        botoes->AddStretchSpacer();
        botoes->Add(fechar);
        wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
        principal->Add(formulario, 1, wxEXPAND);
        principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
        SetSizer(principal);
        formulario->AjustarJanela(this, FromDIP(wxSize(40, 100)));
        fechar->SetFocus();
    }
};

FrameManifesto::FrameManifesto(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "manifesto", database), empresas(ClassManifesto::Empresas(*database))
{
    if (empresas.empty()) {
        throw ERPException(L"Cadastre antes a sua empresa, em Cadastros > Pessoas > Empresas. É com o certificado dela que o ERP busca as notas na Sefaz.");
    }
    SetTitle(Cadastro().Titulo());
    SetRotuloEscolher("&Ver detalhes");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");

    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Empresa:"));
    m_choEmpresa = new wxChoice(this, wxID_ANY);
    const long long ultima = ClassRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Manifesto").LerInteiro("Empresa");
    m_choEmpresa->SetMinSize(FromDIP(wxSize(220, -1)));
    for (const ClassManifesto::Empresa& empresa : empresas) {
        m_choEmpresa->Append(empresa.nome);
        if (empresa.id == wxString::Format("%lld", ultima)) {
            m_choEmpresa->SetSelection(m_choEmpresa->GetCount() - 1);
        }
    }
    if (m_choEmpresa->GetSelection() == wxNOT_FOUND) {
        m_choEmpresa->SetSelection(0);
    }
    AdicionarFiltro(m_choEmpresa);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Mostrar:"));
    m_choManifestacao = new wxChoice(this, wxID_ANY);
    m_choManifestacao->Append("Todas");
    for (const auto& filtro : FILTROS) {
        m_choManifestacao->Append(filtro.second);
    }
    m_choManifestacao->SetSelection(0);
    AdicionarFiltro(m_choManifestacao);
    m_chkSemXML = new wxCheckBox(this, wxID_ANY, L"Só as notas sem o XML");
    AdicionarFiltro(m_chkSemXML);
    m_lblBusca = new wxStaticText(this, wxID_ANY, wxEmptyString);
    AdicionarFiltro(m_lblBusca);

    const auto botao = [this](const wxString& rotulo, const wxArtID& icone, void (FrameManifesto::*funcao)(void)) {
        return Tabela()->AdicionarBotao(rotulo, icone, [this, funcao] { (this->*funcao)(); }, Grid::Painel::EmCima);
    };
    const bool pode = ClassUsuario(*database).Pode("manifestar_nota");
    botao("&Buscar na Sefaz", wxART_FIND, &FrameManifesto::BuscarNaSefaz);
    m_btnManifestar = botao("&Manifestar...", wxART_TICK_MARK, &FrameManifesto::EscolherManifestacao);
    m_btnManifestar->Enable(pode);
    if (!pode) {
        m_btnManifestar->SetToolTip(L"Seu usuário não tem a permissão para manifestar notas.");
    }
    botao("Baixar XM&L", wxART_GO_DOWN, &FrameManifesto::BaixarXML);
    botao("&DANFE", wxART_PRINT, &FrameManifesto::MostrarDanfe);
    m_btnMais = botao("Ma&is...", wxART_LIST_VIEW, &FrameManifesto::MostrarMais);

    m_choEmpresa->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        long long id = 0;
        Empresa().ToLongLong(&id);
        try {
            ClassRegistro(ClassRegistro::CaminhoUsuario(*Database()) + "\\Manifesto").GravarInteiro("Empresa", id);
            MostrarUltimaBusca();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
        AplicarFiltros();
    });
    m_choManifestacao->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { AplicarFiltros(); });
    m_chkSemXML->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { AplicarFiltros(); });
    // Um dialogo aberto sem ShowModal() so se esconderia.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });

    wxSize tamanho = GetSize();
    tamanho.IncTo(FromDIP(wxSize(1080, 620)));
    SetSize(tamanho);
    MostrarUltimaBusca();
    AplicarFiltros();
    Preparar();
    CentreOnParent();
}

const wxString& FrameManifesto::Empresa(void) const
{
    return empresas[m_choEmpresa->GetSelection()].id;
}

void FrameManifesto::AplicarFiltros(void)
{
    std::vector<ClassCadastro::Filtrado> filtros = { { "id_empresa", Empresa() } };
    if (m_choManifestacao->GetSelection() > 0) {
        filtros.push_back({ "manifestacao", FILTROS[m_choManifestacao->GetSelection() - 1].first });
    }
    if (m_chkSemXML->GetValue()) {
        filtros.push_back({ "tem_xml", "0" });
    }
    Cadastro().Filtrar(filtros);
    Repetir();
}

void FrameManifesto::MostrarUltimaBusca(void)
{
    const ClassManifesto::Consulta consulta = ClassManifesto::UltimaConsulta(*Database(), Empresa());
    m_lblBusca->SetLabelText(consulta.ultima.empty() ? wxString(L"Ainda não buscou na Sefaz.") : L"Última busca: " + consulta.ultima +
        (consulta.liberada.empty() ? wxString(".") : L". A Sefaz aceita outra a partir de " + consulta.liberada + "."));
    Layout();
}

wxString FrameManifesto::ProcurarExcluido(const wxString&)
{
    return L"Nenhuma nota encontrada. Confira a empresa e os filtros. As notas novas só aparecem depois de Buscar na Sefaz.";
}

std::vector<wxString> FrameManifesto::Escolhidas(void) const
{
    std::vector<wxString> chaves;
    for (const int linha : Tabela()->LinhasEscolhidas()) {
        chaves.push_back(Tabela()->GetCellValue(linha, 0));
    }
    if (chaves.empty()) {
        throw ERPException(L"Escolha antes as notas na tabela. Para mostrar todas, deixe o campo vazio e clique em Pesquisar.");
    }
    return chaves;
}

wxString FrameManifesto::Escolhida(void) const
{
    const int linha = LinhaAtual();
    return linha >= 0 ? Tabela()->GetCellValue(linha, 0) : Escolhidas().front();
}

ClassSefaz::Executor FrameManifesto::Esperar(wxWindow* janela)
{
    return [janela](const std::function<void(void)>& tarefa) { FrameEspera::Esperar(janela, "Esperando a resposta da Sefaz...", tarefa); };
}

void FrameManifesto::Escolher(void)
{
    if (LinhaAtual() < 0) {
        return;
    }
    try {
        const ClassCadastro::Json nota = Cadastro().Ler(Escolhida());
        FrameManifestoNota(this, "NF-e " + TextoDoJson(nota.at("numero")) + " de " + TextoDoJson(nota.at("nome")), nota, Cadastro().Estrutura(),
            ClassRegistro::CaminhoUsuario(*Database()) + "\\Colunas\\FrameManifestoNota").ShowModal();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameManifesto::BuscarNaSefaz(void)
{
    const ClassManifesto::Resultado resultado = ClassManifesto(*Database(), Esperar(this)).Distribuir(Empresa());
    MostrarUltimaBusca();
    Atualizar();
    wxMessageBox(resultado.mensagem, "Buscar na Sefaz", wxOK | (resultado.ok ? wxICON_INFORMATION : wxICON_WARNING), this);
}

void FrameManifesto::EscolherManifestacao(void)
{
    Escolhidas(); // avisa antes do menu
    wxMenu menu;
    menu.Append(ID_Ciencia, L"&Ciência da operação");
    menu.Append(ID_Confirmacao, L"C&onfirmação da operação");
    menu.Append(ID_NaoRealizada, L"Operação &não realizada...");
    menu.Append(ID_Desconhecimento, L"&Desconhecimento da operação");
    switch (GetPopupMenuSelectionFromUser(menu, ScreenToClient(m_btnManifestar->ClientToScreen(wxPoint(0, m_btnManifestar->GetSize().y))))) {
    case ID_Ciencia: Manifestar(ClassManifesto::CIENCIA); break;
    case ID_Confirmacao: Manifestar(ClassManifesto::CONFIRMACAO); break;
    case ID_NaoRealizada: Manifestar(ClassManifesto::NAO_REALIZADA); break;
    case ID_Desconhecimento: Manifestar(ClassManifesto::DESCONHECIMENTO); break;
    }
}

void FrameManifesto::Manifestar(const wxString& tipo)
{
    const std::vector<wxString> notas = Escolhidas();
    const wxString quais = notas.size() == 1 ? "a NF-e " + Celula(Tabela()->LinhasEscolhidas().front(), "numero") + " de " +
        Celula(Tabela()->LinhasEscolhidas().front(), "nome") : wxString::Format("as %zu notas selecionadas", notas.size());
    const wxString titulo = ClassManifesto::Nome(tipo);
    const auto enviar = [&](wxWindow* janela, const wxString& justificativa) {
        const ClassManifesto::Resultado resultado = ClassManifesto(*Database(), Esperar(janela)).Manifestar(notas, tipo, justificativa);
        wxMessageBox(resultado.mensagem, titulo, wxOK | (resultado.ok ? wxICON_INFORMATION : wxICON_WARNING), janela);
        return resultado.ok;
    };
    if (tipo == ClassManifesto::NAO_REALIZADA) {
        FrameTexto(this, titulo, L"Escreva por que a operação não foi realizada, como a mercadoria devolvida ou recusada na entrega. O motivo vai para a "
            L"Sefaz e para quem emitiu a nota.\n\nÉ para " + quais + ".", notas.size() == 1 ? ClassManifesto::UltimaJustificativa(*Database(), notas[0]) :
            wxString(), "&Enviar para a Sefaz", ClassManifesto::MINIMO, ClassManifesto::MAXIMO, enviar).ShowModal();
    }
    else {
        const wxString pergunta = tipo == ClassManifesto::CIENCIA ? L"Registrar que a empresa sabe d" + quais + L"?\n\nA Sefaz libera o XML completo, e o ERP já o "
            L"baixa. A ciência não é a resposta final: depois, ainda é preciso confirmar a operação ou dizer que ela não foi realizada." :
            tipo == ClassManifesto::CONFIRMACAO ? "Confirmar " + quais + L"?\n\nConfirme só se a mercadoria chegou. Depois disso, quem emitiu não consegue mais "
            L"cancelar a nota." : L"Dizer à Sefaz que a empresa não conhece " + quais + L"?\n\nUse só quando a empresa não fez essa compra e o CNPJ dela foi usado sem "
            L"autorização. Quem emitiu a nota é avisado.";
        if (wxMessageBox(pergunta, titulo, wxYES_NO | (tipo == ClassManifesto::CIENCIA ? wxICON_QUESTION : wxICON_WARNING), this) != wxYES) {
            return;
        }
        try {
            enviar(this, wxString());
        }
        catch (const ERPException&) { // as anteriores ja podem ter sido registradas
            Atualizar();
            throw;
        }
    }
    Atualizar();
}

void FrameManifesto::BaixarXML(void)
{
    const ClassManifesto::Resultado resultado = ClassManifesto(*Database(), Esperar(this)).Baixar(Escolhidas());
    Atualizar();
    wxMessageBox(resultado.mensagem, "Baixar XML", wxOK | (resultado.ok ? wxICON_INFORMATION : wxICON_WARNING), this);
}

void FrameManifesto::MostrarDanfe(void)
{
    const wxString nota = Escolhida();
    const ClassEmissorNFe::Arquivo arquivo = ClassManifesto::LerXML(*Database(), nota);
    const bool cancelada = !Database()->Execute("SELECT 1 FROM manifesto WHERE situacao = 'C' AND id = " + Database()->Escapar(nota)).linhas.empty();
    FrameImpressao(this, ClassDanfe::Desenhar(arquivo.xml, wxImage(), cancelada), arquivo.nome.BeforeFirst('-') + "-danfe.pdf").ShowModal();
}

void FrameManifesto::MostrarMais(void)
{
    wxMenu menu;
    menu.Append(ID_SalvarXML, "&Salvar XML...")->Enable(LinhaAtual() >= 0);
    menu.Append(ID_Comunicacao, L"&Comunicação com a Sefaz");
    switch (GetPopupMenuSelectionFromUser(menu, ScreenToClient(m_btnMais->ClientToScreen(wxPoint(0, m_btnMais->GetSize().y))))) {
    case ID_SalvarXML: SalvarXML(); break;
    case ID_Comunicacao: FrameComunicacao(this, Database(), Empresa(), wxString()).ShowModal(); break;
    }
}

void FrameManifesto::SalvarXML(void)
{
    const std::vector<wxString> notas = Escolhidas();
    if (notas.size() == 1) {
        const ClassEmissorNFe::Arquivo arquivo = ClassManifesto::LerXML(*Database(), notas[0]);
        wxFileDialog dialogo(this, "Salvar XML", wxEmptyString, arquivo.nome, "Arquivo XML (*.xml)|*.xml", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (dialogo.ShowModal() == wxID_OK) {
            SalvarArquivo(dialogo.GetPath(), arquivo.xml);
        }
        return;
    }
    std::vector<ClassEmissorNFe::Arquivo> arquivos;
    for (const int linha : Tabela()->LinhasEscolhidas()) {
        try {
            arquivos.push_back(ClassManifesto::LerXML(*Database(), Tabela()->GetCellValue(linha, 0)));
        }
        catch (const DatabaseException&) {
            throw;
        }
        catch (const ERPException&) { // so o resumo
        }
    }
    if (arquivos.empty()) {
        throw ERPException(L"Nenhuma das notas selecionadas tem o XML completo.");
    }
    wxDirDialog dialogo(this, L"Escolha a pasta para salvar os XML", wxEmptyString, wxDD_DEFAULT_STYLE);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    for (const ClassEmissorNFe::Arquivo& arquivo : arquivos) {
        SalvarArquivo(wxFileName(dialogo.GetPath(), arquivo.nome).GetFullPath(), arquivo.xml);
    }
    wxMessageBox(arquivos.size() == notas.size() ? wxString::Format(L"As %zu notas foram salvas.", notas.size()) : wxString::Format(
        L"%zu de %zu notas foram salvas. As outras ainda não têm o XML completo.", arquivos.size(), notas.size()), "Salvar XML", wxOK | wxICON_INFORMATION, this);
}
