#include "FrameRemanejar.h"
#include "FrameParcelas.h"
#include "Grid.h"
#include "Util.h"

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

FrameRemanejar::FrameRemanejar(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const std::vector<wxString>& ids)
    : FrameBasico(parent, wxID_ANY, "Remanejar contas", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database), remanejamento(*database), antigas(remanejamento.Ler(ids))
{
    Grid* grid = new Grid(this);
    grid->SetMinSize(FromDIP(wxSize(760, 180)));
    for (const Grid::Botao botao : { Grid::Botao::SalvarTXT, Grid::Botao::Copiar, Grid::Botao::Colunas }) {
        grid->MostrarBotao(botao, false);
    }
    grid->SetDados(antigas.tabela);

    const auto valor = [this] { return new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(120, -1)), wxTE_RIGHT); };
    m_txtAcrescimo = valor();
    m_txtDesconto = valor();
    m_spnContas = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1, ClassFinanceiro::MAXIMO_PARCELAS, 1);
    m_txtVencimento = new DateTextCtrl(this);
    m_txtDocumento = new wxTextCtrl(this, wxID_ANY);
    m_txtDocumento->SetMaxLength(40);
    wxString codigos;
    for (const wxString& id : antigas.ids) {
        codigos += (codigos.empty() ? "" : ", ") + id;
    }
    m_txtHistorico = new wxTextCtrl(this, wxID_ANY, ((antigas.ids.size() == 1 ? "Remanejamento da conta " : "Remanejamento das contas ") + codigos).Left(255));
    m_txtHistorico->SetMaxLength(255);
    m_lblTotal = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblTotal->SetFont(m_lblTotal->GetFont().Bold());
    wxButton* ok = new wxButton(this, wxID_OK, "&Remanejar");
    ok->SetDefault();

    wxFlexGridSizer* campos = new wxFlexGridSizer(4, FromDIP(wxSize(8, 8)));
    campos->AddGrowableCol(3);
    const auto campo = [&](const wxString& rotulo, wxWindow* controle, int estica) {
        campos->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL);
        campos->Add(controle, 0, wxALIGN_CENTER_VERTICAL | estica);
    };
    campo(L"Acréscimo:", m_txtAcrescimo, 0);
    campo("Desconto:", m_txtDesconto, 0);
    campo("Quantas contas novas:", m_spnContas, 0);
    campo("Primeiro vencimento:", m_txtVencimento, 0);
    campo("Documento:", m_txtDocumento, wxEXPAND);
    campo(L"Histórico:", m_txtHistorico, wxEXPAND);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_lblTotal, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    botoes->Add(ok);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    wxStaticText* pessoa = new wxStaticText(this, wxID_ANY, wxEmptyString);
    pessoa->SetLabelText((antigas.pagar ? "Contas a pagar a " : "Contas a receber de ") + antigas.pessoa + L", que vão ser trocadas:");
    principal->Add(pessoa, 0, wxEXPAND | wxALL, 10);
    principal->Add(grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(campos, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    MostrarTotal();
    SetSizerAndFit(principal);
    CentreOnParent();
    m_txtAcrescimo->SetFocus();

    for (wxTextCtrl* controle : { m_txtAcrescimo, m_txtDesconto }) {
        controle->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
            event.Skip();
            MostrarTotal();
        });
    }
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        try {
            if (Remanejar()) {
                EndModal(wxID_OK);
            }
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    }, wxID_OK);
}

Decimal FrameRemanejar::Total(void) const
{
    return antigas.aberto + ClassFinanceiro::LerValor(m_txtAcrescimo->GetValue()) - ClassFinanceiro::LerValor(m_txtDesconto->GetValue());
}

void FrameRemanejar::MostrarTotal(void)
{
    wxString total;
    try {
        total = "     Total das novas: " + Dinheiro(Total());
    }
    catch (const ERPException&) {
        // Ainda esta digitando.
    }
    m_lblTotal->SetLabel("Total destas: " + Dinheiro(antigas.aberto) + total);
}

bool FrameRemanejar::Remanejar(void)
{
    ClassRemanejamento::Pedido pedido;
    pedido.ids = antigas.ids;
    pedido.aberto = antigas.aberto;
    pedido.acrescimo = ClassFinanceiro::LerValor(m_txtAcrescimo->GetValue());
    pedido.desconto = ClassFinanceiro::LerValor(m_txtDesconto->GetValue());
    pedido.documento = m_txtDocumento->GetValue().Strip(wxString::both);
    pedido.historico = m_txtHistorico->GetValue().Strip(wxString::both);
    const Decimal total = Total();
    if (total.Sinal() <= 0) {
        throw ERPException(L"O total das contas novas precisa ser maior que zero.");
    }
    const wxDateTime vencimento = m_txtVencimento->Data();
    if (!vencimento.IsValid()) {
        m_txtVencimento->SetFocus();
        throw ERPException(L"Informe o primeiro vencimento.");
    }
    if (vencimento < wxDateTime::Today() && wxMessageBox(L"O vencimento já passou.\n\nDeseja continuar assim mesmo?", L"Confirmação",
        wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return false;
    }
    if (m_spnContas->GetValue() == 1) {
        pedido.parcelas = { { vencimento.FormatISODate(), total } };
    }
    else {
        FrameParcelas frame(this, total, vencimento.FormatISODate(), m_spnContas->GetValue());
        if (frame.ShowModal() != wxID_OK) {
            return false;
        }
        pedido.parcelas = frame.Parcelas();
    }
    const wxBusyCursor ampulheta;
    remanejamento.Remanejar(pedido);
    return true;
}
