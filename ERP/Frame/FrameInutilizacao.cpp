#include "FrameInutilizacao.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"
#include "FrameDetalhes.h"
#include "FrameNumerosSemUso.h"

// Cada opcao do filtro, depois da primeira, que e Todas.
static const std::pair<const char*, const wchar_t*> FILTROS[] = { { ClassInutilizacao::CONTROLE_INTERNO, L"Sem uso, no controle interno" },
    { ClassInutilizacao::USADO_FORA, L"Usados fora do ERP" } };

FrameInutilizacao::FrameInutilizacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "inutilizacao", database), empresas(ClassManifesto::Empresas(*database))
{
    if (empresas.empty()) {
        throw ERPException(L"Cadastre antes a sua empresa, em Cadastros > Pessoas > Empresas.");
    }
    SetTitle(Cadastro().Titulo());
    SetRotuloEscolher("&Ver detalhes");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");

    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Empresa:"));
    m_choEmpresa = new wxChoice(this, wxID_ANY);
    m_choEmpresa->SetMinSize(FromDIP(wxSize(220, -1)));
    const long long ultima = ClassRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Inutilizacao").LerInteiro("Empresa");
    for (const ClassManifesto::Empresa& empresa : empresas) {
        m_choEmpresa->Append(empresa.nome);
        if (empresa.id == wxString::Format("%lld", ultima)) {
            m_choEmpresa->SetSelection(m_choEmpresa->GetCount() - 1);
        }
    }
    if (m_choEmpresa->GetSelection() == wxNOT_FOUND) {
        m_choEmpresa->SetSelection(0);
    }
    AdicionarFiltro(m_choEmpresa);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Mostrar:"));
    m_choSituacao = new wxChoice(this, wxID_ANY);
    m_choSituacao->Append("Todas");
    for (const auto& filtro : FILTROS) {
        m_choSituacao->Append(filtro.second);
    }
    m_choSituacao->SetSelection(0);
    AdicionarFiltro(m_choSituacao);
    m_lblEstado = new wxStaticText(this, wxID_ANY, wxEmptyString);
    AdicionarFiltro(m_lblEstado);

    Tabela()->AdicionarBotao(L"Números sem &uso", wxART_FIND, [this] { MostrarSemUso(); }, Grid::Painel::EmCima);
    wxButton* excluir = Tabela()->AdicionarBotao("&Excluir", wxART_DELETE, [this] { Excluir(); }, Grid::Painel::EmCima);
    if (!ClassUsuario(*database).Pode("inutilizar_numeros")) {
        excluir->Enable(false);
        excluir->SetToolTip(L"Seu usuário não tem a permissão para registrar números sem uso.");
    }

    m_choEmpresa->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        long long id = 0;
        Empresa().id.ToLongLong(&id);
        try {
            ClassRegistro(ClassRegistro::CaminhoUsuario(*Database()) + "\\Inutilizacao").GravarInteiro("Empresa", id);
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
        MostrarEstado();
        AplicarFiltros();
    });
    m_choSituacao->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { AplicarFiltros(); });
    // Um dialogo aberto sem ShowModal() so se esconderia.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });

    wxSize tamanho = GetSize();
    tamanho.IncTo(FromDIP(wxSize(1000, 560)));
    SetSize(tamanho);
    MostrarEstado();
    AplicarFiltros();
    Preparar();
    CentreOnParent();
}

const ClassManifesto::Empresa& FrameInutilizacao::Empresa(void) const
{
    return empresas[m_choEmpresa->GetSelection()];
}

void FrameInutilizacao::AplicarFiltros(void)
{
    std::vector<ClassCadastro::Filtrado> filtros = { { "id_empresa", Empresa().id } };
    if (m_choSituacao->GetSelection() > 0) {
        filtros.push_back({ "situacao", FILTROS[m_choSituacao->GetSelection() - 1].first });
    }
    else {
        filtros.push_back({ "situacao", ClassInutilizacao::SEM_USO, "<" }); // esses estao em Numeros sem uso
    }
    Cadastro().Filtrar(filtros);
    Repetir();
}

void FrameInutilizacao::MostrarEstado(void)
{
    wxString texto;
    try {
        const wxString uf = ClassSefaz::LerUF(*Database(), Empresa().id);
        texto = ClassInutilizacao::Dispensa(uf) ? uf + L": basta registrar aqui, sem pedido à Sefaz." :
            uf + L": exige o pedido à Sefaz, que o ERP ainda não envia.";
    }
    catch (const ERPException& e) {
        texto = e.Mensagem();
    }
    m_lblEstado->SetLabelText(texto);
    Layout();
}

wxString FrameInutilizacao::ProcurarExcluido(const wxString&)
{
    return L"Nenhuma faixa encontrada. Confira a empresa e os filtros. As que falta resolver estão em Números sem uso.";
}

void FrameInutilizacao::Escolher(void)
{
    const int linha = LinhaAtual();
    if (linha < 0) {
        return;
    }
    try {
        const ClassCadastro::Json faixa = Cadastro().Ler(Tabela()->GetCellValue(linha, 0));
        FrameDetalhes(this, L"Números registrados", faixa, Cadastro().Estrutura(),
            ClassRegistro::CaminhoUsuario(*Database()) + "\\Colunas\\FrameInutilizacaoFaixa").ShowModal();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameInutilizacao::MostrarSemUso(void)
{
    if (FrameNumerosSemUso(this, Database(), Empresa().id, Empresa().nome).ShowModal() == wxID_OK) {
        Atualizar();
    }
}

void FrameInutilizacao::Excluir(void)
{
    std::vector<wxString> ids;
    for (const int linha : Tabela()->LinhasEscolhidas()) {
        ids.push_back(Tabela()->GetCellValue(linha, 0));
    }
    if (ids.empty()) {
        throw ERPException(L"Escolha antes as faixas na tabela. Para mostrar todas, deixe o campo vazio e clique em Pesquisar.");
    }
    if (wxMessageBox((ids.size() == 1 ? wxString(L"Excluir a faixa selecionada?") : wxString::Format(L"Excluir as %zu faixas selecionadas?", ids.size())) +
            L"\n\nOs números voltam para Números sem uso, se estiverem sem nota.", "Excluir", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    ClassInutilizacao(*Database()).Excluir(ids);
    Atualizar();
}
