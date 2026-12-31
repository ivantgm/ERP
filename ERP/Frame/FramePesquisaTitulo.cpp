#include "FramePesquisaTitulo.h"
#include "ClassFinanceiro.h"

FramePesquisaTitulo::FramePesquisaTitulo(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, layout, database), tipo(tipo)
{
    const bool pagar = this->tipo == "P";
    Cadastro().Filtrar({ "tipo", this->tipo }); // para TemRegistros()

    AdicionarFiltro(new wxStaticText(this, wxID_ANY, L"Situação:"));
    m_choSituacao = new wxChoice(this, wxID_ANY);
    for (const wxString& opcao : { wxString("Em aberto"), wxString("Vencidas"), wxString(pagar ? "Pagas" : "Recebidas"), wxString("Todas") }) {
        m_choSituacao->Append(opcao);
    }
    m_choSituacao->SetSelection(EmAberto);
    AdicionarFiltro(m_choSituacao);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, L"Período do:"));
    m_choPeriodo = new wxChoice(this, wxID_ANY);
    m_choPeriodo->Append("Vencimento");
    m_choPeriodo->Append(pagar ? "Pagamento" : "Recebimento");
    m_choPeriodo->Append(L"Lançamento");
    m_choPeriodo->SetSelection(0);
    AdicionarFiltro(m_choPeriodo);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "De:"));
    m_txtDe = new DateTextCtrl(this);
    AdicionarFiltro(m_txtDe);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, L"Até:"));
    m_txtAte = new DateTextCtrl(this);
    AdicionarFiltro(m_txtAte);

    m_choSituacao->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        if (m_choSituacao->GetSelection() < Pagas && PorPagamento()) { // em aberto nao tem a data
            m_choPeriodo->SetSelection(0);
        }
        Repetir();
    });
    m_choPeriodo->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        if (PorPagamento() && m_choSituacao->GetSelection() < Pagas) {
            m_choSituacao->SetSelection(Pagas);
        }
        Repetir();
    });
    m_txtDe->Bind(wxEVT_CHAR_HOOK, &FramePesquisaTitulo::OnTecla, this);
    m_txtAte->Bind(wxEVT_CHAR_HOOK, &FramePesquisaTitulo::OnTecla, this);
    SetSize(FromDIP(wxSize(1040, 560)));
    CentreOnParent();
}

// Enter em uma das datas procura de novo, em vez de escolher o registro do cursor.
void FramePesquisaTitulo::OnTecla(wxKeyEvent& event)
{
    if (buscou && (event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER)) {
        Repetir();
        return;
    }
    event.Skip();
}

void FramePesquisaTitulo::AplicarFiltros(void)
{
    using Filtrado = ClassCadastro::Filtrado;
    std::vector<Filtrado> filtros = { { "tipo", tipo } };
    const int situacao = m_choSituacao->GetSelection();
    if (situacao == EmAberto || situacao == Vencidas) {
        filtros.push_back({ "data_pagto", wxEmptyString, "IS NULL" });
    }
    if (situacao == Vencidas) {
        filtros.push_back({ "data_vencimento", ClassFinanceiro(*Database()).VencimentoEmDia(), "<" });
    }
    if (situacao == Pagas) {
        filtros.push_back({ "data_pagto", wxEmptyString, "IS NOT NULL" });
    }
    const wxDateTime de = m_txtDe->Data(), ate = m_txtAte->Data();
    if (de.IsValid() && ate.IsValid() && de > ate) {
        throw ERPException(L"O começo do período é depois do fim.");
    }
    const bool lancamento = m_choPeriodo->GetSelection() == Lancamento; // ts_insert tem tambem a hora
    const wxString coluna = lancamento ? "ts_insert" : PorPagamento() ? "data_pagto" : "data_vencimento";
    if (de.IsValid()) {
        filtros.push_back({ coluna, de.FormatISODate(), ">=" });
    }
    if (ate.IsValid()) {
        filtros.push_back({ coluna, lancamento ? (ate + wxDateSpan::Day()).FormatISODate() : ate.FormatISODate(), lancamento ? "<" : "<=" });
    }
    Cadastro().Filtrar(filtros);
}

DataSet FramePesquisaTitulo::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    buscou = true;
    AplicarFiltros();
    if (tipo != "P") {
        return FramePesquisa::Buscar(texto, pular, quantidade, ordem);
    }
    // No banco, o valor da conta a pagar e negativo.
    std::vector<OrdemCampo> trocada = ordem;
    for (OrdemCampo& campo : trocada) {
        campo.decrescente = campo.decrescente != (campo.coluna == "valor");
    }
    DataSet dados = FramePesquisa::Buscar(texto, pular, quantidade, trocada);
    const std::vector<DataSet::Coluna> colunas = Colunas();
    for (auto& linha : dados.linhas) {
        for (size_t i = 0; i < colunas.size(); i++) {
            if (colunas[i].nome == "valor" && linha[i].StartsWith("-")) {
                linha[i].Remove(0, 1);
            }
        }
    }
    return dados;
}

wxString FramePesquisaTitulo::ProcurarExcluido(const wxString& texto)
{
    return m_choSituacao->GetSelection() == Todas ? L"Nenhuma conta encontrada." :
        L"Nenhuma conta encontrada. Para procurar também nas outras, mude a situação em cima da tabela.";
}
