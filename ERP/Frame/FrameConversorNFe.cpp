#include "FrameConversorNFe.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/tokenzr.h>
#include <functional>
#include <map>

using Json = ClassSchemaNFe::Json;

static const wxChar* const SEM_NOME = L"(sem nome no ERP)";

static wxString Texto(const Json& objeto, const char* nome)
{
    return objeto.contains(nome) ? TextoDoJson(objeto[nome]) : wxString();
}

FrameConversorNFe::FrameConversorNFe(wxWindow* parent)
    : FrameBasico(parent, wxID_ANY, "Conversor de Schemas NF-e")
{
    wxPanel* painel = new wxPanel(this);
    const auto botao = [&](const wxString& rotulo, void (FrameConversorNFe::*funcao)(void)) {
        wxButton* novo = new wxButton(painel, wxID_ANY, rotulo);
        novo->Bind(wxEVT_BUTTON, [this, funcao](wxCommandEvent&) {
            try {
                (this->*funcao)();
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
            }
        });
        return novo;
    };
    wxButton* abrir = botao("&Abrir schemas...", &FrameConversorNFe::Abrir);
    m_btnComparar = botao("&Comparar com o anterior...", &FrameConversorNFe::Comparar);
    m_btnSalvar = botao(L"&Salvar catálogo...", &FrameConversorNFe::Salvar);
    m_btnLayout = botao("Completar &layout...", &FrameConversorNFe::CompletarLayout);
    m_btnComparar->Disable();
    m_btnLayout->Disable();
    m_btnSalvar->Disable();
    m_btnFechar = new wxButton(painel, wxID_ANY, "&Fechar");
    m_btnFechar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });

    wxStaticText* procurar = new wxStaticText(painel, wxID_ANY, "&Procurar:");
    m_txtProcurar = new wxTextCtrl(painel, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(260, -1)));
    m_txtProcurar->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Filtrar(); });

    m_abas = new wxNotebook(painel, wxID_ANY);
    const auto aba = [this](const wxString& titulo, const wxString& arquivo) {
        wxPanel* pagina = new wxPanel(m_abas);
        Grid* grid = new Grid(pagina);
        grid->SetNomeArquivo(arquivo);
        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(grid->Janela(), 1, wxEXPAND | wxALL, 4);
        pagina->SetSizer(sizer);
        m_abas->AddPage(pagina, titulo);
        return grid;
    };
    m_gridCampos = aba("Campos", "nfe_campos");
    m_gridSituacoes = aba("CST e grupos", "nfe_cst");
    m_gridDiferencas = aba(L"Diferenças", "nfe_diferencas");
    campos.colunas = { { "caminho", false, "Campo" }, { "tipo", false, "Tipo" }, { "tamanho", false, "Tamanho" },
        { "requerido", false, L"Obrigatório" }, { "maximo", false, "Repete" }, { "condicoes", false, L"Condição" },
        { "opcoes", false, L"Opções" }, { "descricao", false, L"Descrição" } };
    situacoes.colunas = { { "imposto", false, "Imposto" }, { "campo", false, "Campo" }, { "valor", false, L"Código" },
        { "nome", false, "Nome no ERP" }, { "grupo", false, "Grupo que abre" } };
    diferencas.colunas = { { "mudanca", false, L"Mudança" }, { "caminho", false, "Campo" }, { "detalhe", false, "Detalhe" } };

    m_lblResumo = new wxStaticText(painel, wxID_ANY,
        L"Abra o pacote de schemas baixado do Portal da NF-e (.zip) ou o nfe_v4.00.xsd dele.");

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(abrir);
    botoes->Add(m_btnComparar, 0, wxLEFT, 6);
    botoes->Add(m_btnSalvar, 0, wxLEFT, 6);
    botoes->Add(m_btnLayout, 0, wxLEFT, 6);
    botoes->AddStretchSpacer();
    botoes->Add(procurar, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 12);
    botoes->Add(m_txtProcurar, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
    botoes->Add(m_btnFechar, 0, wxLEFT, 12);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(botoes, 0, wxEXPAND | wxALL, 8);
    sizer->Add(m_abas, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);
    sizer->Add(m_lblResumo, 0, wxEXPAND | wxALL, 8);
    painel->SetSizer(sizer);
    Filtrar(); // os titulos das colunas

    SetMinSize(FromDIP(wxSize(760, 400)));
    SetSize(FromDIP(wxSize(1000, 620)));
    CentreOnParent();
    abrir->SetFocus();
}

wxString FrameConversorNFe::Escolher(const wxString& titulo)
{
    wxFileDialog dialogo(this, titulo, wxEmptyString, wxEmptyString,
        L"Schemas ou catálogo (*.zip;*.xsd;*.json)|*.zip;*.xsd;*.json|Todos os arquivos (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    return dialogo.ShowModal() == wxID_OK ? dialogo.GetPath() : wxString();
}

void FrameConversorNFe::Abrir(void)
{
    const wxString arquivo = Escolher("Abrir schemas da NF-e");
    if (arquivo.empty()) {
        return;
    }
    wxBusyCursor ampulheta;
    const Json novo = ClassSchemaNFe::Abrir(arquivo);
    const NomesCST nomes = LerNomes();
    catalogo = novo; // daqui em diante nada falha: com erro, continua o que estava aberto
    campos.linhas.clear();
    size_t grupos = 0;
    for (const Json& campo : catalogo["campos"]) {
        grupos += campo["tipo"] == "grupo" ? 1 : 0;
        const wxString maximo = Texto(campo, "maximo");
        campos.linhas.push_back({ Texto(campo, "caminho"), Texto(campo, "tipo"), ClassSchemaNFe::Tamanho(campo),
            ClassSchemaNFe::Obrigatorio(campo), maximo == "0" ? wxString("sem limite") : maximo,
            ClassSchemaNFe::Condicoes(campo), ClassSchemaNFe::Opcoes(campo), Texto(campo, "descricao") });
    }
    const size_t sem_nome = MontarSituacoes(nomes);
    diferencas.linhas.clear();
    m_abas->SetPageText(2, L"Diferenças");

    wxString resumo = wxString::Format(L"%s: %zu campos em %zu grupos.", Texto(catalogo, "origem"),
        catalogo["campos"].size() - grupos, grupos);
    if (sem_nome) {
        resumo += wxString::Format(sem_nome == 1 ? L" %zu CST está sem nome no ERP. Veja na aba CST e grupos."
            : L" %zu CST estão sem nome no ERP. Veja na aba CST e grupos.", sem_nome);
    }
    m_lblResumo->SetLabelText(resumo);
    m_btnComparar->Enable();
    m_btnSalvar->Enable();
    m_btnLayout->Enable();
    m_abas->SetSelection(0);
    Filtrar();
}

// Os nomes sao os da familia tributaria, para a nota e ela mostrarem o mesmo.
FrameConversorNFe::NomesCST FrameConversorNFe::LerNomes(void)
{
    const wxString separador = wxFILE_SEP_PATH;
    const Json estrutura = LerJson(PastaPrograma() + separador + "layouts" + separador + "familia_tributaria.struct.json");
    NomesCST nomes;
    const std::function<void(const Json&)> juntar = [&](const Json& objeto) {
        if (!objeto.is_object() || !objeto.contains("campos") || !objeto["campos"].is_object()) {
            return;
        }
        for (const auto& campo : objeto["campos"].items()) {
            if (campo.value().is_object() && campo.value().contains("opcoes") && campo.value()["opcoes"].is_array()) {
                for (const Json& opcao : campo.value()["opcoes"]) {
                    const wxString valor = Texto(opcao, "valor");
                    wxString nome = Texto(opcao, "caption");
                    nome.StartsWith(valor + " ", &nome); // "00 Tributada integralmente"
                    nomes[wxString::FromUTF8(campo.key())][valor] = nome;
                }
            }
            juntar(campo.value());
        }
    };
    juntar(estrutura);
    return nomes;
}

size_t FrameConversorNFe::MontarSituacoes(const NomesCST& nomes)
{
    size_t sem_nome = 0;
    situacoes.linhas.clear();
    for (const Json& situacao : catalogo["situacoes"]) {
        const wxString imposto = Texto(situacao, "imposto"), campo = Texto(situacao, "campo"), valor = Texto(situacao, "valor");
        const auto lista = nomes.find(campo == "CSOSN" ? wxString("csosn") : "cst_" + imposto.Lower());
        const bool tem = lista != nomes.end() && lista->second.count(valor);
        sem_nome += tem ? 0 : 1;
        situacoes.linhas.push_back({ imposto, campo, valor, tem ? lista->second.at(valor) : wxString(SEM_NOME),
            Texto(situacao, "grupo") });
    }
    return sem_nome;
}

void FrameConversorNFe::Comparar(void)
{
    const wxString arquivo = Escolher("Comparar com os schemas de antes");
    if (arquivo.empty()) {
        return;
    }
    wxBusyCursor ampulheta;
    const Json anterior = ClassSchemaNFe::Abrir(arquivo);
    diferencas.linhas.clear();
    std::map<wxString, int> total;
    for (const ClassSchemaNFe::Diferenca& diferenca : ClassSchemaNFe::Comparar(anterior, catalogo)) {
        diferencas.linhas.push_back({ diferenca.mudanca, diferenca.caminho, diferenca.detalhe });
        total[diferenca.mudanca]++;
    }
    m_abas->SetPageText(2, wxString::Format(L"Diferenças (%zu)", diferencas.linhas.size()));
    m_lblResumo->SetLabelText(diferencas.linhas.empty()
        ? wxString::Format(L"%s e %s têm os mesmos campos.", Texto(anterior, "origem"), Texto(catalogo, "origem"))
        : wxString::Format(L"De %s para %s: entraram %d, saíram %d e mudaram %d.", Texto(anterior, "origem"),
            Texto(catalogo, "origem"), total["Entrou"], total["Saiu"], total["Mudou"]));
    m_abas->SetSelection(2);
    Filtrar();
}

void FrameConversorNFe::Salvar(void)
{
    wxFileDialog dialogo(this, L"Salvar catálogo", wxEmptyString, "nfe.catalogo.json",
        "Arquivo JSON (*.json)|*.json", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    wxBusyCursor ampulheta;
    GravarJson(dialogo.GetPath(), catalogo);
    m_lblResumo->SetLabelText(wxString::Format(L"Catálogo gravado em %s.", dialogo.GetPath()));
}

void FrameConversorNFe::CompletarLayout(void)
{
    wxFileDialog dialogo(this, L"Layout que vai receber os dados do catálogo", wxEmptyString, wxEmptyString,
        "Estrutura do layout (*.struct.json)|*.struct.json", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    Json estrutura = LerJson(dialogo.GetPath());
    size_t mudaram = 0;
    diferencas.linhas.clear();
    for (const ClassSchemaNFe::Diferenca& mudanca : ClassSchemaNFe::CompletarLayout(estrutura, catalogo)) {
        diferencas.linhas.push_back({ mudanca.mudanca, mudanca.caminho, mudanca.detalhe });
        mudaram += mudanca.mudanca == "Mudou" ? 1 : 0;
    }
    m_abas->SetPageText(2, wxString::Format(L"Diferenças (%zu)", diferencas.linhas.size()));
    m_abas->SetSelection(2);
    Filtrar();
    const wxString nome = wxFileName(dialogo.GetPath()).GetFullName();
    if (mudaram == 0) {
        m_lblResumo->SetLabelText(wxString::Format(L"%s já está completo.", nome));
        return;
    }
    m_lblResumo->SetLabelText(wxString::Format(L"%s: %zu campos para completar.", nome, mudaram));
    if (wxMessageBox(wxString::Format(L"Gravar em %s as mudanças da lista?", nome), "Completar layout",
        wxYES_NO | wxICON_QUESTION, this) == wxYES) {
        GravarJson(dialogo.GetPath(), estrutura);
        m_lblResumo->SetLabelText(wxString::Format(L"%s gravado, com %zu campos completados.", nome, mudaram));
    }
}

// Mostra so as linhas com todas as palavras digitadas, nas tres tabelas.
void FrameConversorNFe::Filtrar(void)
{
    const wxArrayString palavras = wxStringTokenize(SemAcentos(m_txtProcurar->GetValue()));
    const auto mostrar = [&](const DataSet& todas, Grid* grid) {
        DataSet achadas;
        achadas.colunas = todas.colunas;
        for (const auto& linha : todas.linhas) {
            wxString texto;
            if (!palavras.empty()) {
                for (const wxString& valor : linha) {
                    texto += valor + "\n";
                }
                texto = SemAcentos(texto);
            }
            bool tem = true;
            for (const wxString& palavra : palavras) {
                tem = tem && texto.Contains(palavra);
            }
            if (tem) {
                achadas.linhas.push_back(linha);
            }
        }
        grid->SetDados(achadas);
    };
    mostrar(campos, m_gridCampos);
    mostrar(situacoes, m_gridSituacoes);
    mostrar(diferencas, m_gridDiferencas);
}
