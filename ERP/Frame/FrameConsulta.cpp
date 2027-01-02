#include "FrameConsulta.h"
#include "ClassRegistro.h"
#include "FrameLancamentos.h"
#include "Util.h"
#include <algorithm>

FrameConsulta::FrameConsulta(wxWindow* parent, const wxString& titulo, std::shared_ptr<ClassDatabase> database)
    : FrameBasico(parent, wxID_ANY, titulo), consulta(*database), database(database)
{
    SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
    m_filtros = new wxFlexGridSizer(8, FromDIP(wxSize(8, 8)));
}

void FrameConsulta::AdicionarFiltro(const wxString& rotulo, wxWindow* controle)
{
    if (rotulo.empty()) {
        m_filtros->AddSpacer(0);
    }
    else {
        m_filtros->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL);
    }
    m_filtros->Add(controle, 0, wxALIGN_CENTER_VERTICAL | (wxDynamicCast(controle, wxChoice) ? wxEXPAND : 0));
    if (DateTextCtrl* data = dynamic_cast<DateTextCtrl*>(controle)) {
        data->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
            if (event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER) {
                Atualizar();
                return;
            }
            event.Skip();
        });
    }
    controle->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    controle->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Repetir(); });
}

void FrameConsulta::Montar(const wxSize& tamanho)
{
    // Depois dos filtros, tambem na ordem do Tab.
    m_btnConsultar = new wxButton(this, wxID_ANY, "Co&nsultar");
    m_btnConsultar->SetDefault();
    m_grid = new Grid(this);
    m_grid->SetNomeArquivo(GetTitle());
    m_lblResumo = new wxStaticText(this, wxID_ANY, "Escolha os filtros e use Consultar.");
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    m_btnVer = new wxButton(this, wxID_ANY, L"&Ver lançamentos...");
    m_btnVer->Disable();
    m_btnFechar = new wxButton(this, wxID_ANY, "&Fechar");

    m_btnConsultar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Atualizar(); });
    m_btnVer->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { DaLinha([this](int linha) { Ver(linha); }); });
    m_btnFechar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
    m_grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent& event) {
        m_grid->Marcar(event.GetRow());
        DaLinha([this](int linha) { Ver(linha); });
    });
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    wxBoxSizer* cima = new wxBoxSizer(wxHORIZONTAL);
    cima->Add(m_filtros, 1, wxALIGN_CENTER_VERTICAL);
    cima->Add(m_btnConsultar, 0, wxALIGN_BOTTOM | wxLEFT, 12);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(m_btnVer);
    botoes->Add(m_btnFechar, 0, wxLEFT, 8);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(cima, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_lblResumo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizer(principal);
    SetMinClientSize(principal->GetMinSize()); // para nenhum filtro ficar cortado
    SetSize(FromDIP(tamanho));
    CentreOnParent();
}

wxString FrameConsulta::Data(const DateTextCtrl* campo)
{
    const wxDateTime data = campo->Data();
    return data.IsValid() ? data.FormatISODate() : wxString();
}

wxString FrameConsulta::Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

void FrameConsulta::Atualizar(void)
{
    DataSet dados;
    resumo.clear();
    try {
        const wxBusyCursor ampulheta;
        dados = Consultar();
        consultou = true;
        if (dados.linhas.empty()) {
            resumo = (resumo.empty() ? resumo : resumo + "     ") + L"Nenhum lançamento encontrado.";
        }
    }
    catch (const ERPException& e) {
        dados = DataSet();
        resumo.clear();
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
    if (!dados.colunas.empty()) {
        m_grid->SetDados(dados);
    }
    else if (m_grid->GetNumberRows() > 0) {
        m_grid->DeleteRows(0, m_grid->GetNumberRows()); // nao fica o de antes, que era de outros filtros
    }
    m_btnVer->Enable(!dados.linhas.empty());
    for (wxButton* botao : botoes) {
        botao->Enable(!dados.linhas.empty());
    }
    if (!dados.linhas.empty()) {
        m_grid->Marcar(0);
    }
    m_lblResumo->SetLabelText(resumo);
    Layout();
}

void FrameConsulta::AdicionarBotao(const wxString& rotulo, std::function<void(int linha)> funcao)
{
    wxButton* botao = new wxButton(this, wxID_ANY, rotulo);
    botao->Disable();
    botao->MoveBeforeInTabOrder(m_btnFechar);
    m_btnFechar->GetContainingSizer()->Insert(m_btnFechar->GetContainingSizer()->GetItemCount() - 1, botao, 0, wxLEFT, 8);
    botao->Bind(wxEVT_BUTTON, [this, funcao](wxCommandEvent&) { DaLinha(funcao); });
    botoes.push_back(botao);
    Layout();
}

void FrameConsulta::Ver(int linha)
{
    const Lista lista = Lancamentos(linha);
    FrameLancamentos(this, database, lista.titulo, lista.sql).ShowModalTodos();
}

void FrameConsulta::DaLinha(const std::function<void(int linha)>& funcao)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= m_grid->GetNumberRows()) {
        return;
    }
    try {
        funcao(linha);
        Atualizar(); // um deles pode ter mudado
        m_grid->Marcar(std::min(linha, m_grid->GetNumberRows() - 1));
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
