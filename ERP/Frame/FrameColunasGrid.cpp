#include "FrameColunasGrid.h"
#include <algorithm>

FrameColunasGrid::FrameColunasGrid(wxWindow* parent, const std::vector<ColunaGrid>& colunas, bool guarda)
    : FrameBasico(parent, wxID_ANY, "Colunas da tabela", wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), colunas(colunas)
{
    wxArrayString linhas; // os textos entram depois; o wxWidgets 3.2 nao aceita um vector aqui
    linhas.Add(wxEmptyString, colunas.size());
    m_lista = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(300, 220)), linhas);
    m_btnSubir = new wxButton(this, wxID_ANY, "&Subir");
    m_btnDescer = new wxButton(this, wxID_ANY, "&Descer");
    wxButton* restaurar = new wxButton(this, wxID_ANY, L"&Restaurar padrão");
    m_txtTitulo = new wxTextCtrl(this, wxID_ANY);
    m_txtTitulo->SetMaxLength(100);

    wxBoxSizer* lateral = new wxBoxSizer(wxVERTICAL);
    lateral->Add(m_btnSubir, 0, wxEXPAND);
    lateral->Add(m_btnDescer, 0, wxEXPAND | wxTOP, 6);
    lateral->Add(restaurar, 0, wxEXPAND | wxTOP, 18);
    wxBoxSizer* meio = new wxBoxSizer(wxHORIZONTAL);
    meio->Add(m_lista, 1, wxEXPAND | wxRIGHT, 8);
    meio->Add(lateral);
    wxBoxSizer* titulo = new wxBoxSizer(wxHORIZONTAL);
    titulo->Add(new wxStaticText(this, wxID_ANY, L"Título da coluna:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    titulo->Add(m_txtTitulo, 1);
    wxButton* ok = new wxButton(this, wxID_OK, "&OK");
    ok->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(ok);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(new wxStaticText(this, wxID_ANY, L"Marque as colunas que devem aparecer:"), 0, wxALL, 10);
    principal->Add(meio, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(titulo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(new wxStaticText(this, wxID_ANY, guarda
        ? L"O ajuste fica salvo para o seu usuário, neste computador."
        : L"O ajuste vale enquanto a tela estiver aberta."), 0, wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);

    m_lista->Bind(wxEVT_LISTBOX, [this](wxCommandEvent& event) { Escolher(event.GetSelection()); });
    m_lista->Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent& event) {
        this->colunas[event.GetInt()].visivel = m_lista->IsChecked(event.GetInt());
    });
    m_txtTitulo->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        const int item = m_lista->GetSelection();
        ColunaGrid& coluna = this->colunas[item];
        coluna.titulo = m_txtTitulo->GetValue().Strip(wxString::both);
        if (coluna.titulo == coluna.original) {
            coluna.titulo.clear(); // segue o de fabrica
        }
        MostrarColuna(item);
    });
    m_btnSubir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Mover(-1); });
    m_btnDescer->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Mover(1); });
    restaurar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { RestaurarPadrao(); });
    ok->Bind(wxEVT_BUTTON, &FrameColunasGrid::OnOk, this);

    for (size_t i = 0; i < colunas.size(); i++) {
        MostrarColuna(static_cast<int>(i));
    }
    Escolher(0);
    m_lista->SetFocus();
    CentreOnParent();
}

void FrameColunasGrid::MostrarColuna(int item)
{
    const ColunaGrid& coluna = colunas[item];
    const wxString texto = coluna.titulo.empty() ? coluna.original : coluna.titulo + " (" + coluna.original + ")";
    if (m_lista->GetString(item) != texto) {
        m_lista->SetString(item, texto);
    }
    m_lista->Check(item, coluna.visivel);
}

void FrameColunasGrid::Escolher(int item)
{
    m_lista->SetSelection(item);
    m_txtTitulo->ChangeValue(colunas[item].titulo.empty() ? colunas[item].original : colunas[item].titulo);
    m_btnSubir->Enable(item > 0);
    m_btnDescer->Enable(item + 1 < static_cast<int>(colunas.size()));
}

void FrameColunasGrid::Mover(int passo)
{
    const int item = m_lista->GetSelection();
    std::swap(colunas[item], colunas[item + passo]);
    MostrarColuna(item);
    MostrarColuna(item + passo);
    Escolher(item + passo);
    if (!(passo < 0 ? m_btnSubir : m_btnDescer)->IsEnabled()) {
        m_lista->SetFocus(); // chegou na ponta: senao o foco iria para o Restaurar
    }
}

void FrameColunasGrid::RestaurarPadrao(void)
{
    std::sort(colunas.begin(), colunas.end(), [](const ColunaGrid& a, const ColunaGrid& b) { return a.indice < b.indice; });
    for (size_t i = 0; i < colunas.size(); i++) {
        colunas[i].titulo.clear();
        colunas[i].visivel = true;
        colunas[i].largura = 0;
        MostrarColuna(static_cast<int>(i));
    }
    Escolher(0);
}

void FrameColunasGrid::OnOk(wxCommandEvent& event)
{
    if (std::none_of(colunas.begin(), colunas.end(), [](const ColunaGrid& coluna) { return coluna.visivel; })) {
        wxMessageBox(L"Deixe pelo menos uma coluna marcada.", L"Atenção", wxOK | wxICON_WARNING, this);
        return;
    }
    EndModal(wxID_OK);
}
