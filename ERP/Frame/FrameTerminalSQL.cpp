#include "FrameTerminalSQL.h"
#include <wx/artprov.h>
#include <wx/wupdlock.h>

enum {
    ID_EXECUTAR_SQL = 10001
};

FrameTerminalSQL::FrameTerminalSQL(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameBasico(parent, wxID_ANY, "Terminal SQL")
{
    wxAcceleratorEntry acc[1];
    acc[0].Set(wxACCEL_NORMAL, WXK_F5, ID_EXECUTAR_SQL);
    SetAcceleratorTable(wxAcceleratorTable(1, acc));
    Bind(wxEVT_MENU, &FrameTerminalSQL::OnExecutarSQL, this, ID_EXECUTAR_SQL);

    // Barra de botoes
    wxPanel* painelBotoes = new wxPanel(this);
    wxBoxSizer* sizerBotoes = new wxBoxSizer(wxHORIZONTAL);
    wxButton* executar = new wxButton(painelBotoes, wxID_ANY, "&Executar (F5)");
    executar->SetBitmap(wxArtProvider::GetBitmap(wxART_GO_FORWARD, wxART_BUTTON, wxSize(16, 16)));
    executar->SetBitmapPosition(wxLEFT);
    executar->Bind(wxEVT_BUTTON, &FrameTerminalSQL::OnExecutarSQL, this);
    sizerBotoes->Add(executar, 0, wxALL, 3);
    painelBotoes->SetSizer(sizerBotoes);

    // Estrutura e editor em cima, resultado embaixo
    m_splitPrincipal = new wxSplitterWindow(this, wxID_ANY,
        wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3D);
    m_splitSuperior = new wxSplitterWindow(m_splitPrincipal, wxID_ANY,
        wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3D);
    m_splitPrincipal->SetMinimumPaneSize(80);
    m_splitSuperior->SetMinimumPaneSize(80);

    m_tree = new wxTreeCtrl(m_splitSuperior, wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxTR_DEFAULT_STYLE | wxTR_HAS_BUTTONS | wxTR_LINES_AT_ROOT);
    m_texto = new wxStyledTextCtrl(m_splitSuperior, wxID_ANY);
    ConfigurarEditor();

    m_grid = new Grid(m_splitPrincipal);
    m_grid->SetNomeArquivo("consulta");

    wxBoxSizer* sizerPrincipal = new wxBoxSizer(wxVERTICAL);
    sizerPrincipal->Add(painelBotoes, 0, wxEXPAND);
    sizerPrincipal->Add(m_splitPrincipal, 1, wxEXPAND);
    SetSizer(sizerPrincipal);
    SetMinSize(wxSize(500, 350));
    SetSize(wxSize(900, 600));

    m_splitSuperior->SplitVertically(m_tree, m_texto, 250);
    m_splitPrincipal->SplitHorizontally(m_splitSuperior, m_grid->Janela(), 250);

    SetDatabase(database);
    m_texto->SetFocus();
}

void FrameTerminalSQL::ConfigurarEditor(void)
{
    m_texto->SetMarginType(0, wxSTC_MARGIN_NUMBER);
    m_texto->SetMarginWidth(0, 40);
    m_texto->SetLexer(wxSTC_LEX_SQL);
    m_texto->SetKeyWords(0,
        "select insert update delete from where join left right inner group by having "
        "create table alter drop index view trigger procedure function returns set into values "
        "and or not is null in exists like primary key foreign unique constraint default check case when then else end "
        "order limit offset distinct as on union all between asc desc begin commit rollback");
    wxFont font(11, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    m_texto->StyleSetFont(wxSTC_STYLE_DEFAULT, font);
    m_texto->StyleSetForeground(wxSTC_STYLE_DEFAULT, wxColour(30, 30, 30));
    m_texto->StyleClearAll();
    m_texto->StyleSetForeground(wxSTC_SQL_WORD, wxColour(0, 0, 200));
    m_texto->StyleSetBold(wxSTC_SQL_WORD, true);
    m_texto->StyleSetForeground(wxSTC_SQL_STRING, wxColour(160, 32, 240));
    m_texto->StyleSetForeground(wxSTC_SQL_CHARACTER, wxColour(160, 32, 240));
    m_texto->StyleSetForeground(wxSTC_SQL_NUMBER, wxColour(255, 100, 0));
    m_texto->StyleSetForeground(wxSTC_SQL_COMMENT, wxColour(0, 150, 0));
    m_texto->StyleSetForeground(wxSTC_SQL_COMMENTLINE, wxColour(0, 150, 0));
    m_texto->StyleSetForeground(wxSTC_SQL_COMMENTDOC, wxColour(0, 130, 0));
    m_texto->StyleSetItalic(wxSTC_SQL_COMMENT, true);
    m_texto->StyleSetItalic(wxSTC_SQL_COMMENTLINE, true);
}

void FrameTerminalSQL::SetDatabase(std::shared_ptr<ClassDatabase> database)
{
    this->database = database;
    SetTitle("Terminal SQL - " + database->Descricao());
    m_tree->DeleteAllItems();
    if (!database->Conectado()) {
        return; // a janela principal ja avisou
    }
    try {
        CarregarEstrutura();
    }
    catch (const DatabaseException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameTerminalSQL::CarregarEstrutura(void)
{
    const std::vector<TabelaInfo> nova = database->GetEstrutura();
    // So redesenha se mudou, para nao fechar os itens que o usuario abriu.
    if (!m_tree->IsEmpty() && nova == estrutura) {
        return;
    }
    estrutura = nova;

    wxWindowUpdateLocker bloqueio(m_tree);
    m_tree->DeleteAllItems();
    const wxTreeItemId raiz = m_tree->AddRoot("Estrutura dos dados");
    for (const auto& tabela : estrutura) {
        const wxTreeItemId item_tabela = m_tree->AppendItem(raiz, tabela.nome);
        for (const auto& campo : tabela.campos) {
            const wxTreeItemId item_campo = m_tree->AppendItem(item_tabela, campo.nome);
            m_tree->AppendItem(item_campo, campo.tipo);
        }
    }
    m_tree->Expand(raiz);
}

void FrameTerminalSQL::OnExecutarSQL(wxCommandEvent& event)
{
    wxString erro;
    try {
        wxBusyCursor ampulheta;
        m_grid->SetDados(database->Execute(m_texto->GetText()));
    }
    catch (const DatabaseException& e) {
        erro = e.Mensagem();
    }

    // Mesmo com erro, um comando anterior pode ter criado ou alterado tabelas.
    try {
        CarregarEstrutura();
    }
    catch (const DatabaseException& e) {
        if (erro.empty()) {
            erro = e.Mensagem();
        }
    }

    if (!erro.empty()) {
        wxMessageBox(erro, "Erro", wxOK | wxICON_ERROR, this);
    }
}
