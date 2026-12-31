#include "FrameFluxoCaixa.h"

FrameFluxoCaixa::FrameFluxoCaixa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameConsulta(parent, "Fluxo de caixa previsto", database)
{
    m_choEmpresa = new EmpresaChoice(this, *database);
    AdicionarFiltro("Empresa:", m_choEmpresa);
    m_txtAte = new DateTextCtrl(this);
    m_txtAte->SetData(wxDateTime::Today() + wxDateSpan::Months(3));
    AdicionarFiltro(L"De hoje até:", m_txtAte);
    m_choAgrupar = new wxChoice(this, wxID_ANY);
    for (const wxChar* opcao : { L"Dia", L"Semana", L"Mês" }) { // na ordem de Agrupar
        m_choAgrupar->Append(opcao);
    }
    m_choAgrupar->SetSelection(0);
    AdicionarFiltro("Somar por:", m_choAgrupar);
    m_chkVencidas = new wxCheckBox(this, wxID_ANY, "Contar as ven&cidas");
    m_chkVencidas->SetValue(true);
    AdicionarFiltro(wxEmptyString, m_chkVencidas);
    Montar(wxSize(960, 560));
}

wxString FrameFluxoCaixa::Nome(const ClassConsultaFinanceira::Previsto& periodo)
{
    const auto data = [](const wxString& iso) { return DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(iso)); };
    return periodo.vencidas ? wxString("Vencidas") : periodo.de == periodo.ate ? data(periodo.de) : data(periodo.de) + " a " + data(periodo.ate);
}

DataSet FrameFluxoCaixa::Consultar(void)
{
    empresa = m_choEmpresa->Empresa();
    const wxString ate = Data(m_txtAte);
    fluxo = consulta.Prever(empresa, ate, static_cast<ClassConsultaFinanceira::Agrupar>(m_choAgrupar->GetSelection()), m_chkVencidas->GetValue());
    DataSet dados;
    dados.colunas = { { "periodo", false, L"Período" }, { "entradas", true, "A receber" }, { "saidas", true, "A pagar" }, { "diferenca", true, L"Diferença" },
        { "saldo", true, "Saldo previsto" } };
    for (const ClassConsultaFinanceira::Previsto& periodo : fluxo.periodos) {
        dados.linhas.push_back({ Nome(periodo), Dinheiro(periodo.entradas), Dinheiro(-periodo.saidas), Dinheiro(periodo.entradas + periodo.saidas),
            Dinheiro(periodo.saldo) });
    }
    const auto data = [](const wxString& iso) { return DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(iso)); };
    SetResumo(wxString::Format(L"Saldo hoje: %s     A receber: %s     A pagar: %s     Saldo em %s: %s", Dinheiro(fluxo.hoje), Dinheiro(fluxo.entradas),
        Dinheiro(-fluxo.saidas), data(ate), Dinheiro(fluxo.final)) +
        (fluxo.negativo.empty() ? wxString() : L"\nAtenção: o saldo fica negativo em " + data(fluxo.negativo) + "."));
    return dados;
}

FrameConsulta::Lista FrameFluxoCaixa::Lancamentos(int linha) const
{
    const ClassConsultaFinanceira::Previsto& periodo = fluxo.periodos.at(linha);
    return { "Fluxo de caixa previsto - " + Nome(periodo), consulta.SqlDoPrevisto(empresa, periodo) };
}
