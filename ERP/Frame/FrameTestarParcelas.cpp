#include "FrameTestarParcelas.h"
#include "ClassException.h"
#include "ClassFinanceiro.h"
#include "Grid.h"
#include "Util.h"

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

FrameTestarParcelas::FrameTestarParcelas(wxWindow* parent, const ClassParcelas::Condicao& condicao)
    : FrameBasico(parent, wxID_ANY, L"Testar condição de pagamento", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    condicao(condicao)
{
    m_txtValor = new wxTextCtrl(this, wxID_ANY, "1000,00", wxDefaultPosition, FromDIP(wxSize(120, -1)), wxTE_RIGHT);
    m_txtBase = new DateTextCtrl(this);
    m_txtBase->SetData(wxDateTime::Today());
    wxButton* gerar = new wxButton(this, wxID_ANY, "&Gerar");
    gerar->SetDefault();
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(520, 260)));
    for (const Grid::Botao botao : { Grid::Botao::SalvarTXT, Grid::Botao::Copiar, Grid::Botao::Colunas }) {
        m_grid->MostrarBotao(botao, false);
    }
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);

    wxBoxSizer* campos = new wxBoxSizer(wxHORIZONTAL);
    campos->Add(new wxStaticText(this, wxID_ANY, "&Valor:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    campos->Add(m_txtValor, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 16);
    campos->Add(new wxStaticText(this, wxID_ANY, "&Data base:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    campos->Add(m_txtBase, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 16);
    campos->Add(gerar, 0, wxALIGN_CENTER_VERTICAL);
    wxBoxSizer* rodape = new wxBoxSizer(wxHORIZONTAL);
    rodape->Add(m_lblResumo, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    rodape->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxStaticText* nome = new wxStaticText(this, wxID_ANY, wxEmptyString);
    nome->SetLabelText(condicao.nome);
    nome->SetFont(nome->GetFont().Bold());
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(nome, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(campos, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(rodape, 0, wxEXPAND | wxALL, 10);
    Gerar();
    SetSizerAndFit(principal);
    CentreOnParent();
    m_txtValor->SetFocus();
    m_txtValor->SelectAll();

    gerar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        try {
            Gerar();
        }
        catch (const ERPException& e) {
            m_grid->SetDados(DataSet()); // as de antes nao sao destes valores
            m_lblResumo->SetLabel(wxEmptyString);
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
}

void FrameTestarParcelas::Gerar(void)
{
    static const wxString SEMANA[] = { "domingo", "segunda", L"terça", "quarta", "quinta", "sexta", L"sábado" };
    const Decimal valor = ClassFinanceiro::LerValor(m_txtValor->GetValue());
    if (valor.Sinal() <= 0) {
        throw ERPException(L"Informe o valor que vai ser dividido.");
    }
    const wxDateTime base = m_txtBase->Data();
    if (!base.IsValid()) {
        throw ERPException(L"Informe a data base.");
    }
    const std::vector<ClassParcelas::Parcela> parcelas = ClassParcelas::Gerar(valor, base.FormatISODate(), condicao);
    DataSet dados;
    dados.colunas = { { "vencimento", false, "Vencimento" }, { "semana", false, "Dia da semana" }, { "dias", true, "Dias da data base" }, { "valor", true, "Valor" } };
    for (const ClassParcelas::Parcela& parcela : parcelas) {
        wxDateTime dia;
        dia.ParseISODate(parcela.vencimento);
        dados.linhas.push_back({ DateTextCtrl::DataParaTexto(dia), SEMANA[dia.GetWeekDay()],
            wxString::Format("%d", ClassParcelas::DiasEntre(base.FormatISODate(), parcela.vencimento)), Dinheiro(parcela.valor) });
    }
    m_grid->SetDados(dados);
    m_lblResumo->SetLabel(wxString::Format(L"Soma: %s. Prazo médio: %s dias.", Dinheiro(valor),
        FormatarNumero(ClassParcelas::PrazoMedio(parcelas, base.FormatISODate()).Arredondar(1).Texto(1), 1)));
}
