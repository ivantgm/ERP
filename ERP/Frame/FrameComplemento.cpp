#include "FrameComplemento.h"
#include "ClassFinanceiro.h"
#include "Util.h"
#include <wx/wupdlock.h>

using Tipo = ClassComplemento::Tipo;

enum { COL_ITEM, COL_PRODUTO, COL_QUANTIDADE, COL_PRECO, COL_TOTAL, COL_DIGITADO, COLUNAS };

FrameComplemento::FrameComplemento(wxWindow* parent, const Json& original, bool muda_impostos, const Acao& acao)
    : FrameBasico(parent, wxID_ANY, "Nota complementar", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    itens(original.at("itens")), acao(acao), tipos({ Tipo::Preco, Tipo::Quantidade }), digitado(itens.size())
{
    wxArrayString nomes;
    nomes.Add(L"O &preço ficou menor que o certo");
    nomes.Add(L"A &quantidade ficou menor que a certa");
    if (muda_impostos) { // sem a permissao, nao daria para digitar o que faltou
        tipos.push_back(Tipo::Imposto);
        nomes.Add(L"Só um &imposto ficou menor que o certo");
    }
    m_rbxTipo = new wxRadioBox(this, wxID_ANY, L"O que aconteceu", wxDefaultPosition, wxDefaultSize, nomes, 1, wxRA_SPECIFY_COLS);
    m_lblExplica = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_grid = new wxGrid(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(800, 220)));
    m_grid->CreateGrid(static_cast<int>(itens.size()), COLUNAS);
    m_grid->SetRowLabelSize(0);
    m_grid->DisableDragRowSize();
    m_grid->SetTabBehaviour(wxGrid::Tab_Leave);
    const std::vector<std::pair<const wchar_t*, int>> colunas = { { L"Item", 45 }, { L"Produto", 285 }, { L"Quantidade", 90 }, { L"Preço", 95 },
        { L"Total", 100 }, { L"", 160 } };
    for (int i = 0; i < COLUNAS; i++) {
        m_grid->SetColLabelValue(i, colunas[i].first);
        m_grid->SetColSize(i, FromDIP(colunas[i].second));
    }
    for (int i = 0; i < m_grid->GetNumberRows(); i++) {
        const Json& item = itens[i];
        m_grid->SetCellValue(i, COL_ITEM, wxString::Format("%d", i + 1));
        m_grid->SetCellValue(i, COL_PRODUTO, TextoDoJson(item.at("descricao")));
        m_grid->SetCellValue(i, COL_QUANTIDADE, FormatarNumero(TextoDoJson(item.at("quantidade")), 0));
        m_grid->SetCellValue(i, COL_PRECO, ClassComplemento::PrecoNaTela(ClassComplemento::Preco(item)));
        m_grid->SetCellValue(i, COL_TOTAL, ClassComplemento::PrecoNaTela(Decimal::DoJson(item.at("valor_total"))));
        for (int j = 0; j < COL_DIGITADO; j++) {
            m_grid->SetReadOnly(i, j);
            m_grid->SetCellBackgroundColour(i, j, m_grid->GetLabelBackgroundColour());
            if (j >= COL_QUANTIDADE) {
                m_grid->SetCellAlignment(i, j, wxALIGN_RIGHT, wxALIGN_CENTER);
            }
        }
    }
    wxButton* continuar = new wxButton(this, wxID_OK, "C&ontinuar");
    continuar->SetDefault();

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(continuar, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_rbxTipo, 0, wxEXPAND | wxALL, 12);
    principal->Add(m_lblExplica, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
    principal->Add(m_grid, 1, wxEXPAND | wxLEFT | wxRIGHT, 12);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    SetSizer(principal);
    MudarTipo();
    principal->SetSizeHints(this);
    CentreOnParent();

    m_rbxTipo->Bind(wxEVT_RADIOBOX, [this](wxCommandEvent&) { MudarTipo(); });
    m_grid->Bind(wxEVT_GRID_CELL_CHANGING, &FrameComplemento::OnMudando, this);
    m_grid->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent& event) { // no formato da tela
        if (Escolhido() != Tipo::Imposto) {
            const Decimal& valor = digitado[event.GetRow()];
            m_grid->SetCellValue(event.GetRow(), COL_DIGITADO, !valor.Sinal() ? wxString() : Escolhido() == Tipo::Preco ? ClassComplemento::PrecoNaTela(valor) :
                FormatarNumero(valor.Texto(0), 0));
        }
    });
    Bind(wxEVT_CHAR_HOOK, &FrameComplemento::OnTecla, this);
    continuar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Continuar(); });
    m_rbxTipo->SetFocus();
}

void FrameComplemento::MudarTipo(void)
{
    const wxWindowUpdateLocker bloqueio(this);
    m_grid->DisableCellEditControl();
    const Tipo tipo = Escolhido();
    m_lblExplica->SetLabel(tipo == Tipo::Preco ?
        L"Digite o preço certo de cada unidade, só nos itens que saíram a menos. O ERP calcula a diferença e os impostos dela." :
        tipo == Tipo::Quantidade ? L"Digite só a quantidade que faltou, e não a total. O preço e os impostos são os da nota original." :
        L"Marque os itens em que faltou imposto. Na próxima tela, abra cada um e digite, na aba do imposto, só o valor que faltou.");
    m_grid->SetColLabelValue(COL_DIGITADO, tipo == Tipo::Preco ? L"Preço certo" : tipo == Tipo::Quantidade ? L"Quantidade que faltou" : L"Faltou imposto");
    digitado.assign(itens.size(), Decimal());
    for (int i = 0; i < m_grid->GetNumberRows(); i++) {
        const bool marcar = tipo == Tipo::Imposto;
        m_grid->SetCellRenderer(i, COL_DIGITADO, marcar ? static_cast<wxGridCellRenderer*>(new wxGridCellBoolRenderer) : new wxGridCellStringRenderer);
        m_grid->SetCellEditor(i, COL_DIGITADO, marcar ? static_cast<wxGridCellEditor*>(new wxGridCellBoolEditor) : new wxGridCellTextEditor);
        m_grid->SetCellAlignment(i, COL_DIGITADO, marcar ? wxALIGN_CENTER : wxALIGN_RIGHT, wxALIGN_CENTER);
        m_grid->SetCellValue(i, COL_DIGITADO, wxEmptyString);
    }
    if (tipo == Tipo::Imposto && itens.size() == 1) { // nao ha o que escolher
        digitado[0] = 1;
        m_grid->SetCellValue(0, COL_DIGITADO, "1");
    }
    if (m_grid->GetNumberRows() > 0) {
        m_grid->SetGridCursor(0, COL_DIGITADO);
    }
    Layout();
}

void FrameComplemento::OnMudando(wxGridEvent& event)
{
    try {
        digitado[event.GetRow()] = Escolhido() == Tipo::Imposto ? Decimal(event.GetString() == "1" ? 1 : 0) : ClassFinanceiro::LerValor(event.GetString());
    }
    catch (const ERPException& e) {
        event.Veto(); // volta o que estava
        const wxString mensagem = e.Mensagem();
        CallAfter([this, mensagem] { wxMessageBox(mensagem, "Erro", wxOK | wxICON_ERROR, this); }); // a celula ainda esta mudando
    }
}

// O Esc com uma celula aberta so desiste dela, e nao fecha a janela.
void FrameComplemento::OnTecla(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_ESCAPE && m_grid->IsCellEditControlShown()) {
        wxGridCellEditor* editor = m_grid->GetCellEditor(m_grid->GetGridCursorRow(), m_grid->GetGridCursorCol());
        editor->Reset();
        editor->DecRef();
        m_grid->DisableCellEditControl();
        return;
    }
    event.Skip();
}

void FrameComplemento::Continuar(void)
{
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    try {
        acao(Escolhido(), digitado);
        EndModal(wxID_OK);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        m_grid->SetFocus();
    }
}
