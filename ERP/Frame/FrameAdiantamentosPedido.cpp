#include "FrameAdiantamentosPedido.h"
#include "ClassFinanceiro.h"
#include "ClassRegistro.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <functional>

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

// Pede o valor e o vencimento de uma conta. So fecha quando "gravar" nao falhar.
class FrameValorVencimento : public FrameBasico<wxDialog>
{
public:
    using Gravar = std::function<void(const Decimal& valor, const wxString& vencimento)>;

    FrameValorVencimento(wxWindow* parent, const wxString& titulo, const wxString& explicacao, const Decimal& valor, const Gravar& gravar)
        : FrameBasico(parent, wxID_ANY, titulo, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE), gravar(gravar)
    {
        wxStaticText* texto = new wxStaticText(this, wxID_ANY, explicacao);
        texto->Wrap(FromDIP(420));
        m_txtValor = new wxTextCtrl(this, wxID_ANY, valor.Sinal() > 0 ? Dinheiro(valor) : wxString(), wxDefaultPosition, FromDIP(wxSize(140, -1)), wxTE_RIGHT);
        m_txtVencimento = new DateTextCtrl(this);
        m_txtVencimento->SetData(wxDateTime::Today());
        wxFlexGridSizer* campos = new wxFlexGridSizer(2, 10, 10);
        campos->Add(new wxStaticText(this, wxID_ANY, "Valor"), 0, wxALIGN_CENTRE_VERTICAL);
        campos->Add(m_txtValor);
        campos->Add(new wxStaticText(this, wxID_ANY, "Vencimento"), 0, wxALIGN_CENTRE_VERTICAL);
        campos->Add(m_txtVencimento);
        wxButton* ok = new wxButton(this, wxID_OK, "&Gravar");
        ok->SetDefault();
        wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
        botoes->AddStretchSpacer();
        botoes->Add(ok, 0, wxRIGHT, 8);
        botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"));
        wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
        principal->Add(texto, 0, wxALL, 12);
        principal->Add(campos, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);
        principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
        SetSizerAndFit(principal);
        CentreOnParent();
        ok->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Confirmar(); });
        m_txtValor->SetFocus();
        m_txtValor->SelectAll();
    }

private:
    const Gravar gravar;
    wxTextCtrl* m_txtValor;
    DateTextCtrl* m_txtVencimento;

    void Confirmar(void)
    {
        try {
            const wxDateTime vencimento = m_txtVencimento->Data();
            gravar(ClassFinanceiro::LerValor(m_txtValor->GetValue()), vencimento.IsValid() ? vencimento.FormatISODate() : wxString());
            EndModal(wxID_OK);
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    }
};

FrameAdiantamentosPedido::FrameAdiantamentosPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassAdiantamento::Json& pedido)
    : FrameBasico(parent, wxID_ANY, "Adiantamentos do pedido de compra " + TextoDoJson(pedido.at("id")), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    adiantamento(*database), pedido(pedido), id(TextoDoJson(pedido.at("id")))
{
    m_lblSaldo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblSaldo->SetFont(m_lblSaldo->GetFont().Bold());
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(760, 220)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    const bool pode = adiantamento.Pode();
    for (wxButton* botao : { m_grid->AdicionarBotao(L"&Lançar...", wxART_NEW, [this] { Lancar(); }, Grid::Painel::EmCima),
            m_grid->AdicionarBotao("Co&brar do fornecedor...", wxART_UNDO, [this] { Cobrar(); }, Grid::Painel::EmCima),
            m_grid->AdicionarBotao("E&xcluir", wxART_DELETE, [this] { Excluir(); }, Grid::Painel::EmCima) }) {
        botao->Enable(pode);
    }
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(new wxStaticText(this, wxID_ANY, pode ? L"O pagamento é feito em Operações > Contas a Pagar > Pagar contas." : L"Seu usuário não tem a permissão para lançar adiantamentos."), 0,
        wxALIGN_CENTER_VERTICAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_lblSaldo, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    Mostrar();
    SetSizerAndFit(principal);
    CentreOnParent();
    m_grid->SetFocus();
}

void FrameAdiantamentosPedido::Mostrar(void)
{
    const ClassAdiantamento::Saldo saldo = adiantamento.Ler(id);
    wxString texto = wxString::Format(L"Total do pedido: %s     Em aberto: %s     Pago: %s     Usado: %s", Dinheiro(ClassAdiantamento::Total(pedido)), Dinheiro(saldo.aberto),
        Dinheiro(saldo.pago), Dinheiro(saldo.usado));
    if (saldo.devolver.Sinal() > 0) {
        texto += L"     A devolver: " + Dinheiro(saldo.devolver);
    }
    m_lblSaldo->SetLabelText(texto + L"     Disponível: " + Dinheiro(saldo.Disponivel()));
    m_grid->SetDados(adiantamento.Listar(id));
    if (m_grid->GetNumberRows() > 0) {
        m_grid->Marcar(0);
    }
    Layout();
}

void FrameAdiantamentosPedido::Lancar(void)
{
    adiantamento.ConferirLancar(pedido);
    wxString conta;
    if (FrameValorVencimento(this, L"Lançar adiantamento", L"O ERP cria uma conta a pagar ao fornecedor. Depois de paga, ela abate as parcelas das entradas deste pedido.", Decimal(),
            [&](const Decimal& valor, const wxString& vencimento) { conta = adiantamento.Lancar(id, valor, vencimento); }).ShowModal() != wxID_OK) {
        return;
    }
    Mostrar();
    wxMessageBox(wxString::Format(L"A conta a pagar %s foi criada. Pague em Operações > Contas a Pagar > Pagar contas.", conta), L"Lançar adiantamento", wxOK | wxICON_INFORMATION, this);
}

void FrameAdiantamentosPedido::Cobrar(void)
{
    const Decimal disponivel = adiantamento.Ler(id).Disponivel();
    if (disponivel.Sinal() <= 0) {
        throw ERPException(L"Este pedido não tem adiantamento pago e ainda não usado.");
    }
    if (FrameValorVencimento(this, "Cobrar do fornecedor", L"Use quando o fornecedor vai devolver o que foi pago e não vai ser usado. O ERP cria uma conta a receber dele.", disponivel,
            [&](const Decimal& valor, const wxString& vencimento) { adiantamento.Cobrar(id, valor, vencimento); }).ShowModal() == wxID_OK) {
        Mostrar();
    }
}

void FrameAdiantamentosPedido::Excluir(void)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= m_grid->GetNumberRows()) {
        throw ERPException(L"Escolha antes uma linha da lista.");
    }
    const wxString conta = m_grid->GetCellValue(linha, 0);
    if (wxMessageBox(wxString::Format(L"Deseja excluir a conta %s? Só o que está em aberto pode ser excluído.", conta), L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
        adiantamento.Excluir(conta);
        Mostrar();
    }
}
