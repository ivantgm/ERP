#include "FrameParcelas.h"
#include "DateTextCtrl.h"
#include "Util.h"

enum { COL_VENCIMENTO, COL_VALOR };

FrameParcelas::FrameParcelas(wxWindow* parent, const Decimal& valor, const wxString& vencimento, int quantidade)
    : FrameBasico(parent, wxID_ANY, "Parcelas", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    valor(valor), vencimento(vencimento), quantidade(quantidade)
{
    m_choIntervalo = new wxChoice(this, wxID_ANY);
    m_choIntervalo->Append(L"Todo mês, no mesmo dia");
    m_choIntervalo->Append("De tantos em tantos dias:");
    m_choIntervalo->SetSelection(0);
    m_spnDias = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1, 365, 30);
    m_spnDias->Disable();
    wxBoxSizer* intervalo = new wxBoxSizer(wxHORIZONTAL);
    intervalo->Add(new wxStaticText(this, wxID_ANY, "&Vencimentos:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    intervalo->Add(m_choIntervalo, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    intervalo->Add(m_spnDias, 0, wxALIGN_CENTER_VERTICAL);
    CriarTela(intervalo);
    Dividir();

    m_choIntervalo->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        m_spnDias->Enable(m_choIntervalo->GetSelection() == 1);
        Dividir();
    });
    m_spnDias->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { Dividir(); });
}

FrameParcelas::FrameParcelas(wxWindow* parent, const Decimal& valor, const std::vector<ClassParcelas::Parcela>& parcelas, const wxString& origem)
    : FrameBasico(parent, wxID_ANY, "Parcelas", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    valor(valor), quantidade(static_cast<int>(parcelas.size())), parcelas(parcelas)
{
    wxStaticText* texto = new wxStaticText(this, wxID_ANY, wxEmptyString);
    texto->SetLabelText(origem);
    wxBoxSizer* topo = new wxBoxSizer(wxHORIZONTAL);
    topo->Add(texto, 1);
    CriarTela(topo);
    for (int i = 0; i < quantidade; i++) {
        Mostrar(i);
    }
}

void FrameParcelas::CriarTela(wxSizer* topo)
{
    m_grid = new wxGrid(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(400, 300)));
    m_grid->CreateGrid(quantidade, 2);
    m_grid->SetColLabelValue(COL_VENCIMENTO, "Vencimento");
    m_grid->SetColLabelValue(COL_VALOR, "Valor");
    m_grid->SetColSize(COL_VENCIMENTO, FromDIP(140));
    m_grid->SetColSize(COL_VALOR, FromDIP(140));
    m_grid->SetRowLabelSize(FromDIP(60));
    m_grid->DisableDragRowSize();
    for (int i = 0; i < quantidade; i++) {
        m_grid->SetCellAlignment(i, COL_VALOR, wxALIGN_RIGHT, wxALIGN_CENTER);
    }
    m_lblSoma = new wxStaticText(this, wxID_ANY, wxEmptyString);

    wxButton* ok = new wxButton(this, wxID_OK, "&Gravar");
    ok->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_lblSoma, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    botoes->Add(ok);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(topo, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_grid, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(new wxStaticText(this, wxID_ANY, L"Para mudar um vencimento ou um valor, digite em cima dele."), 0, wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);

    SetSizerAndFit(principal);
    CentreOnParent();
    m_grid->SetFocus();

    m_grid->Bind(wxEVT_GRID_CELL_CHANGING, &FrameParcelas::OnMudando, this);
    m_grid->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent& event) { Mostrar(event.GetRow()); }); // no formato da tela
    Bind(wxEVT_CHAR_HOOK, &FrameParcelas::OnTecla, this);
    Bind(wxEVT_BUTTON, &FrameParcelas::OnOk, this, wxID_OK);
}

void FrameParcelas::Dividir(void)
{
    parcelas = ClassParcelas::Dividir(valor, vencimento, quantidade, m_choIntervalo->GetSelection() == 1 ? m_spnDias->GetValue() : 0);
    for (int i = 0; i < quantidade; i++) {
        Mostrar(i);
    }
}

void FrameParcelas::Mostrar(int linha)
{
    wxDateTime data;
    data.ParseISODate(parcelas[linha].vencimento);
    m_grid->SetCellValue(linha, COL_VENCIMENTO, DateTextCtrl::DataParaTexto(data));
    m_grid->SetCellValue(linha, COL_VALOR, FormatarNumero(parcelas[linha].valor.Texto(2), 2));
    Somar();
}

Decimal FrameParcelas::Soma(void) const
{
    Decimal soma;
    for (const ClassParcelas::Parcela& parcela : parcelas) {
        soma += parcela.valor;
    }
    return soma;
}

void FrameParcelas::Somar(void)
{
    const Decimal falta = valor - Soma();
    wxString texto = "Soma: " + FormatarNumero(Soma().Texto(2), 2);
    if (falta.Sinal() != 0) {
        texto += wxString::Format(falta.Sinal() > 0 ? L". Faltam %s" : L". Sobram %s", FormatarNumero((falta.Sinal() > 0 ? falta : -falta).Texto(2), 2));
    }
    m_lblSoma->SetLabel(texto);
}

void FrameParcelas::Mudar(int linha, int coluna, const wxString& texto)
{
    if (coluna == COL_VENCIMENTO) {
        const wxDateTime data = DateTextCtrl::TextoParaData(texto);
        if (!data.IsValid()) {
            throw ERPException("Informe o vencimento da parcela.");
        }
        parcelas[linha].vencimento = data.FormatISODate();
        return;
    }
    const Decimal novo = ClassFinanceiro::LerValor(texto);
    if (novo.Sinal() <= 0) {
        throw ERPException("O valor da parcela precisa ser maior que zero.");
    }
    parcelas[linha].valor = novo;
}

void FrameParcelas::OnMudando(wxGridEvent& event)
{
    try {
        Mudar(event.GetRow(), event.GetCol(), event.GetString());
    }
    catch (const ERPException& e) {
        event.Veto(); // volta o que estava
        const wxString mensagem = e.Mensagem();
        CallAfter([this, mensagem] { wxMessageBox(mensagem, "Erro", wxOK | wxICON_ERROR, this); }); // a celula ainda esta mudando
    }
}

// O Esc com uma celula aberta so desiste dela, e nao fecha a janela.
void FrameParcelas::OnTecla(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_ESCAPE && m_grid->IsCellEditControlShown()) {
        wxGridCellEditor* editor = m_grid->GetCellEditor(m_grid->GetGridCursorRow(), m_grid->GetGridCursorCol());
        editor->Reset(); // volta o que estava
        editor->DecRef();
        m_grid->DisableCellEditControl();
        return;
    }
    event.Skip();
}

void FrameParcelas::OnOk(wxCommandEvent& event)
{
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    if (Soma() != valor) {
        wxMessageBox(wxString::Format(L"A soma das parcelas é %s, e o valor da conta é %s. Acerte os valores.",
            FormatarNumero(Soma().Texto(2), 2), FormatarNumero(valor.Texto(2), 2)), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }
    for (size_t i = 1; i < parcelas.size(); i++) {
        if (parcelas[i].vencimento < parcelas[i - 1].vencimento) { // em ISO, a ordem do texto e a das datas
            wxMessageBox(wxString::Format(L"O vencimento da parcela %d é antes do da anterior.", static_cast<int>(i + 1)), "Erro", wxOK | wxICON_ERROR, this);
            m_grid->SetGridCursor(static_cast<int>(i), COL_VENCIMENTO);
            return;
        }
    }
    event.Skip();
}
