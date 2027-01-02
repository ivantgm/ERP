#include "FrameAnexosPedido.h"
#include "ClassRegistro.h"
#include "Util.h"
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <algorithm>

FrameAnexosPedido::FrameAnexosPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id)
    : FrameBasico(parent, wxID_ANY, "Anexos do pedido de compra " + id, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    pedido(*database), id(id)
{
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(760, 240)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    m_grid->AdicionarBotao("&Incluir arquivos...", wxART_NEW, [this] { Incluir(); }, Grid::Painel::EmCima);
    m_grid->AdicionarBotao("&Abrir", wxART_FILE_OPEN, [this] { Abrir(); }, Grid::Painel::EmCima);
    m_grid->AdicionarBotao("Sal&var como...", wxART_FILE_SAVE_AS, [this] { Salvar(); }, Grid::Painel::EmCima);
    m_grid->AdicionarBotao("E&xcluir", wxART_DELETE, [this] { Excluir(); }, Grid::Painel::EmCima);
    m_grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent& event) {
        m_grid->Marcar(event.GetRow());
        try {
            Abrir();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(new wxStaticText(this, wxID_ANY, wxString::Format(L"Cada arquivo pode ter até %d MB.", ClassPedidoCompra::MAXIMO_ANEXO / 1024 / 1024)), 0, wxALIGN_CENTER_VERTICAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    Mostrar();
    CentreOnParent();
    m_grid->SetFocus();
}

void FrameAnexosPedido::Mostrar(void)
{
    m_grid->SetDados(pedido.Anexos(id));
    if (m_grid->GetNumberRows() > 0) {
        m_grid->Marcar(0);
    }
}

wxString FrameAnexosPedido::Escolhido(void) const
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= m_grid->GetNumberRows()) {
        throw ERPException(L"Escolha antes um arquivo da lista.");
    }
    return m_grid->GetCellValue(linha, 0);
}

void FrameAnexosPedido::Incluir(void)
{
    wxFileDialog dialogo(this, "Incluir arquivos no pedido", wxEmptyString, wxEmptyString, "Todos os arquivos|*", wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    wxArrayString arquivos;
    dialogo.GetPaths(arquivos);
    Incluir(arquivos);
}

void FrameAnexosPedido::Incluir(const wxArrayString& arquivos)
{
    wxString falhas; // um que nao serve nao impede os outros
    for (const wxString& arquivo : arquivos) {
        try {
            const wxBusyCursor ampulheta;
            pedido.IncluirAnexo(id, arquivo);
        }
        catch (const ExcluidoException& e) {
            if (wxMessageBox(e.Mensagem() + "\n\nDeseja restaurar esse arquivo?", L"Arquivo excluído", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
                pedido.RestaurarAnexo(e.Chave());
            }
        }
        catch (const ERPException& e) {
            falhas += (falhas.empty() ? "" : "\n\n") + e.Mensagem();
        }
    }
    Mostrar();
    if (!falhas.empty()) {
        throw ERPException(falhas);
    }
}

// O nome pode ter vindo de outro sistema.
static wxString NomeSeguro(wxString nome)
{
    for (const wxUniChar letra : wxString("/\\:*?\"<>|")) {
        nome.Replace(wxString(letra), "_");
    }
    return nome;
}

void FrameAnexosPedido::Abrir(void)
{
    const wxString anexo = Escolhido();
    const wxBusyCursor ampulheta;
    AbrirCopia(pedido.LerAnexo(anexo), "erp-anexo-" + anexo);
}

void FrameAnexosPedido::AbrirCopia(const ClassPedidoCompra::Anexo& lido, const wxString& da_copia)
{
    static const wxString PROGRAMAS = " exe com bat cmd msi msp scr pif cpl js jse vbs vbe wsf wsh ps1 reg lnk url hta jar sh desktop ";
    const wxString nome = NomeSeguro(lido.nome), extensao = wxFileName(nome).GetExt().Lower();
    if (PROGRAMAS.Contains(" " + extensao + " ")) {
        throw ERPException(wxString::Format(L"\"%s\" é um programa, e por segurança o ERP não abre programas. Use Salvar como, se você confia nele.", lido.nome));
    }
    const wxString pasta = wxFileName(wxStandardPaths::Get().GetTempDir(), da_copia).GetFullPath();
    if (!wxFileName::Mkdir(pasta, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
        throw ERPException(wxString::Format(L"Não foi possível criar a pasta \"%s\".", pasta));
    }
    const wxString arquivo = wxFileName(pasta, nome).GetFullPath();
    SalvarArquivo(arquivo, lido.conteudo);
    if (!wxLaunchDefaultApplication(arquivo)) {
        throw ERPException(wxString::Format(L"O computador não tem um programa para abrir \"%s\". Use Salvar como.", lido.nome));
    }
}

void FrameAnexosPedido::Salvar(void)
{
    const ClassPedidoCompra::Anexo lido = pedido.LerAnexo(Escolhido());
    wxFileDialog dialogo(this, "Salvar o anexo", wxEmptyString, NomeSeguro(lido.nome), "Todos os arquivos|*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialogo.ShowModal() == wxID_OK) {
        SalvarArquivo(dialogo.GetPath(), lido.conteudo);
    }
}

void FrameAnexosPedido::Excluir(void)
{
    const wxString anexo = Escolhido(), nome = m_grid->GetCellValue(m_grid->GetGridCursorRow(), 1);
    if (wxMessageBox(wxString::Format(L"Deseja excluir o arquivo \"%s\" deste pedido?", nome), L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    pedido.ExcluirAnexo(anexo);
    Mostrar();
}
