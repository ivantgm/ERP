#include "FrameFluxoCaixa.h"
#include "FramePedidosPrevistos.h"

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
    m_chkPedidos = new wxCheckBox(this, wxID_ANY, "&Mostrar os pedidos de compra");
    m_chkPedidos->SetValue(true);
    AdicionarFiltro(wxEmptyString, m_chkPedidos);
    Montar(wxSize(1060, 560));
    AdicionarBotao("Ver &pedidos...", [this](int linha) { VerPedidos(linha); });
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
    const bool mostrar = m_chkPedidos->GetValue();
    pedidos = mostrar ? consulta.PedidosPrevistos(empresa) : std::vector<ClassConsultaFinanceira::DoPedido>();
    fluxo = consulta.Prever(empresa, ate, static_cast<ClassConsultaFinanceira::Agrupar>(m_choAgrupar->GetSelection()), m_chkVencidas->GetValue(), pedidos);
    DataSet dados;
    dados.colunas = { { "periodo", false, L"Período" }, { "entradas", true, "A receber" }, { "saidas", true, "A pagar" }, { "diferenca", true, L"Diferença" },
        { "saldo", true, "Saldo previsto" } };
    static const size_t DOS_PEDIDOS = 3; // depois do A pagar
    if (mostrar) {
        dados.colunas.insert(dados.colunas.begin() + DOS_PEDIDOS, { "pedidos", true, "Pedidos de compra" });
    }
    for (const ClassConsultaFinanceira::Previsto& periodo : fluxo.periodos) {
        dados.linhas.push_back({ Nome(periodo), Dinheiro(periodo.entradas), Dinheiro(-periodo.saidas), Dinheiro(periodo.entradas + periodo.saidas + periodo.pedidos),
            Dinheiro(periodo.saldo) });
        if (mostrar) {
            dados.linhas.back().insert(dados.linhas.back().begin() + DOS_PEDIDOS, Dinheiro(-periodo.pedidos));
        }
    }
    const auto data = [](const wxString& iso) { return DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(iso)); };
    SetResumo(wxString::Format(L"Saldo hoje: %s     A receber: %s     A pagar: %s%s     Saldo em %s: %s", Dinheiro(fluxo.hoje), Dinheiro(fluxo.entradas),
        Dinheiro(-fluxo.saidas), mostrar ? "     Pedidos de compra: " + Dinheiro(-fluxo.pedidos) : wxString(), data(ate), Dinheiro(fluxo.final)) +
        (fluxo.negativo.empty() ? wxString() : L"\nAtenção: o saldo fica negativo em " + data(fluxo.negativo) + ".") +
        (fluxo.sem_data.Sinal() == 0 ? wxString() : L"\nFicam de fora R$ " + Dinheiro(fluxo.sem_data) + L" de pedidos de compra sem previsão de entrega."));
    return dados;
}

FrameConsulta::Lista FrameFluxoCaixa::Lancamentos(int linha) const
{
    const ClassConsultaFinanceira::Previsto& periodo = fluxo.periodos.at(linha);
    return { "Fluxo de caixa previsto - " + Nome(periodo), consulta.SqlDoPrevisto(empresa, periodo) };
}

// Com dois cliques em uma linha que so tem pedidos, mostra os pedidos.
void FrameFluxoCaixa::Ver(int linha)
{
    const ClassConsultaFinanceira::Previsto& periodo = fluxo.periodos.at(linha);
    if (periodo.entradas.Sinal() == 0 && periodo.saidas.Sinal() == 0 && periodo.pedidos.Sinal() != 0) {
        VerPedidos(linha);
        return;
    }
    FrameConsulta::Ver(linha);
}

void FrameFluxoCaixa::VerPedidos(int linha)
{
    const ClassConsultaFinanceira::Previsto& periodo = fluxo.periodos.at(linha);
    std::vector<ClassConsultaFinanceira::DoPedido> deste;
    for (const ClassConsultaFinanceira::DoPedido& pedido : pedidos) {
        if (!periodo.vencidas && !pedido.data.empty() && !(pedido.data < periodo.de) && !(pedido.data > periodo.ate)) {
            deste.push_back(pedido);
        }
    }
    if (deste.empty()) {
        throw ERPException(L"Nenhum pedido de compra entra nesta linha.");
    }
    FramePedidosPrevistos(this, Banco(), "Pedidos de compra - " + Nome(periodo), deste).ShowModal();
}
