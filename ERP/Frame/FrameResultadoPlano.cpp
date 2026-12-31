#include "FrameResultadoPlano.h"

FrameResultadoPlano::FrameResultadoPlano(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameConsulta(parent, "Resultado por plano de contas", database)
{
    const auto lista = [this](const wxString& rotulo, const std::vector<wxString>& opcoes) {
        wxChoice* escolha = new wxChoice(this, wxID_ANY);
        escolha->Append(opcoes);
        escolha->SetSelection(0);
        AdicionarFiltro(rotulo, escolha);
        return escolha;
    };
    const wxDateTime hoje = wxDateTime::Today();
    m_txtDe = new DateTextCtrl(this);
    m_txtDe->SetData(wxDateTime(1, hoje.GetMonth(), hoje.GetYear()));
    AdicionarFiltro("De:", m_txtDe);
    m_txtAte = new DateTextCtrl(this);
    m_txtAte->SetData(hoje.GetLastMonthDay());
    AdicionarFiltro(L"Até:", m_txtAte);
    m_choData = lista("Pela data da:", { "Baixa", L"Emissão" });
    m_choContas = lista("Contas:", { "Do resultado", "Todas" });
    m_choEmpresa = new EmpresaChoice(this, *database);
    AdicionarFiltro("Empresa:", m_choEmpresa);
    std::vector<wxString> nomes = { "Todos" };
    for (const auto& linha : database->Execute("SELECT id, nome FROM centro_custo WHERE u_delete IS NULL ORDER BY nome").linhas) {
        centros.push_back(linha[0]);
        nomes.push_back(linha[1]);
    }
    m_choCentro = lista("Centro de custo:", nomes);
    m_choCentro->SetMaxSize(FromDIP(wxSize(200, -1)));
    m_choNiveis = lista(L"Níveis:", { "Todos", "1", "2", "3" });
    Montar(wxSize(1060, 620));
}

DataSet FrameResultadoPlano::Consultar(void)
{
    filtro.empresa = m_choEmpresa->Empresa();
    filtro.centro = m_choCentro->GetSelection() == 0 ? wxString() : centros[m_choCentro->GetSelection() - 1];
    filtro.de = Data(m_txtDe);
    filtro.ate = Data(m_txtAte);
    filtro.emissao = m_choData->GetSelection() == 1;
    filtro.resultado = m_choContas->GetSelection() == 0;
    const ClassConsultaFinanceira::Resultado resultado = consulta.Calcular(filtro);
    const int niveis = m_choNiveis->GetSelection();
    contas.clear();
    DataSet dados;
    dados.colunas = { { "codigo", false, L"Código" }, { "nome", false, "Conta" }, { "valor", true, "Valor" }, { "percentual", true, "% das receitas" } };
    for (const ClassConsultaFinanceira::Conta& conta : resultado.contas) {
        if (niveis == 0 || conta.nivel <= niveis) {
            contas.push_back(conta);
            dados.linhas.push_back({ conta.codigo, wxString(' ', static_cast<size_t>(4 * (conta.nivel - 1))) + conta.nome, Dinheiro(conta.valor),
                conta.tem_percentual ? Dinheiro(conta.percentual) : wxString() });
        }
    }
    const wxString nome = filtro.resultado ? L"Resultado" : L"Diferença";
    SetResumo(wxString::Format(filtro.resultado ? L"Receitas: %s     Custos e despesas: %s     %s: %s" : L"Entradas: %s     Saídas: %s     %s: %s",
        Dinheiro(resultado.receitas), Dinheiro(-resultado.despesas), nome, Dinheiro(resultado.receitas + resultado.despesas)));
    return dados;
}

FrameConsulta::Lista FrameResultadoPlano::Lancamentos(int linha) const
{
    const ClassConsultaFinanceira::Conta& conta = contas.at(linha);
    return { (conta.codigo.empty() ? wxString() : conta.codigo + " ") + conta.nome, consulta.SqlDaConta(filtro, conta) };
}
