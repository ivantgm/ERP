#include "Lookup.h"
#include "ClassEstrutura.h"
#include "JSONCtrlFactory.h"
#include "ClassException.h"
#include <wx/bmpbndl.h>
#include <algorithm>

using Json = Lookup::Json;

static const char* const LUPA =
    "<svg viewBox='0 0 16 16'><circle cx='6.5' cy='6.5' r='4.5' fill='#d6ebff' stroke='#3a6ea5' stroke-width='1.6'/>"
    "<path d='M10 10 L14.3 14.3' stroke='#8a5a2b' stroke-width='2.4' stroke-linecap='round'/></svg>";
static const char* const FICHA =
    "<svg viewBox='0 0 16 16'><rect x='1.5' y='2.5' width='13' height='11' fill='#ffffff' stroke='#3a6ea5' stroke-width='1.2'/>"
    "<rect x='1.5' y='2.5' width='13' height='2.6' fill='#3a6ea5'/>"
    "<path d='M3.5 7.5 H6 M3.5 10.5 H6' stroke='#606060' stroke-width='1.2'/>"
    "<path d='M7.5 7.5 H12.5 M7.5 10.5 H12.5' stroke='#e0a030' stroke-width='1.6'/></svg>";

Lookup::Lookup(wxWindow* parent, wxWindow* area, const Campo& campo, const std::vector<Edit>& edits,
    const Json& valor, const Json& vazio, Funcoes funcoes)
    : wxPanel(parent), JSONCtrl(campo, valor), area(area), vazio(vazio), funcoes(std::move(funcoes)), edits(edits)
{
    wxBoxSizer* sizer = new wxBoxSizer(wxHORIZONTAL);
    for (size_t i = 0; i < this->edits.size(); i++) {
        Edit& edit = this->edits[i];
        edit.controle = new TextCtrl(this);
        const int texto = edit.controle->GetTextExtent(wxString('0', edit.largura > 0 ? edit.largura : 10)).x;
        const wxSize tamanho(texto + FromDIP(14), -1);
        edit.controle->SetInitialSize(tamanho);
        edit.controle->SetMinSize(tamanho);
        edit.controle->SetToolTip(edit.nome);
        edit.controle->SetHint(edit.nome);
        if (edit.uso == Uso::Leitura) {
            edit.controle->SetEditable(false);
            edit.controle->DisableFocusFromKeyboard();
        }
        else {
            edit.controle->Bind(wxEVT_TEXT, [this, i](wxCommandEvent&) { AoDigitar(static_cast<int>(i)); });
            edit.controle->Bind(wxEVT_KILL_FOCUS, &Lookup::OnSair, this);
        }
        sizer->Add(edit.controle, edit.largura > 0 ? 0 : 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    }
    m_btnCadastro = CriarBotao(FICHA, "Cadastro (F2)", &Lookup::Cadastrar);
    m_btnPesquisar = CriarBotao(LUPA, "Pesquisar (F3)", &Lookup::Pesquisar);
    sizer->Add(m_btnCadastro, 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(m_btnPesquisar, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 2);
    SetSizer(sizer);

    SetValor(valor);
    Bind(wxEVT_CHAR_HOOK, &Lookup::OnTecla, this);
}

wxBitmapButton* Lookup::CriarBotao(const char* imagem, const wxString& dica, void (Lookup::* acao)(void))
{
    const int altura = edits[0].controle->GetBestSize().y;
    wxBitmapButton* botao = new wxBitmapButton(this, wxID_ANY, wxBitmapBundle::FromSVG(imagem, wxSize(16, 16)),
        wxDefaultPosition, wxSize(altura + FromDIP(4), altura));
    botao->SetToolTip(dica);
    botao->DisableFocusFromKeyboard();
    botao->Bind(wxEVT_BUTTON, [this, acao](wxCommandEvent&) { (this->*acao)(); });
    return botao;
}

void Lookup::SetValor(const Json& novo)
{
    valor = novo;
    pendente = -1;
    for (const Edit& edit : edits) {
        edit.controle->ChangeValue(funcoes.texto(edit.campo, valor));
        if (edit.controle->HasFocus()) {
            edit.controle->SelectAll();
        }
    }
}

bool Lookup::Vazio(void) const
{
    return std::all_of(edits.begin(), edits.end(), [](const Edit& edit) { return edit.controle->IsEmpty(); });
}

int Lookup::EditDaPesquisa(void) const
{
    const auto edit = std::find_if(edits.begin(), edits.end(), [](const Edit& outro) { return outro.uso == Uso::Pesquisa; });
    return edit == edits.end() ? 0 : static_cast<int>(edit - edits.begin());
}

void Lookup::Focar(int indice)
{
    edits[indice].controle->SetFocus();
    edits[indice].controle->SelectAll();
}

void Lookup::Escolher(const Json& novo)
{
    SetValor(novo);
    Alterou();
}

void Lookup::PermitirEdicao(bool permitir)
{
    edicao = permitir;
    for (const Edit& edit : edits) {
        edit.controle->SetEditable(permitir && edit.uso != Uso::Leitura);
    }
    m_btnPesquisar->Enable(permitir);
    m_btnCadastro->Enable(permitir);
}

void Lookup::SetFocus(void)
{
    const auto edit = std::find_if(edits.begin(), edits.end(), [](const Edit& outro) { return outro.uso != Uso::Leitura; });
    Focar(Pendente() ? pendente : edit == edits.end() ? 0 : static_cast<int>(edit - edits.begin()));
}

bool Lookup::Procurar(void)
{
    const Edit& edit = edits[pendente];
    const wxString texto = edit.controle->GetValue().Strip(wxString::both);
    Json achado = valor;
    if (texto.empty()) {
        achado = vazio;
    }
    else if (edit.uso == Uso::Chave) {
        achado = funcoes.ler(edit.campo, texto);
    }
    else if (!funcoes.pesquisar(texto, false, achado)) {
        SetValor(valor); // volta o texto de antes
        return false;
    }
    Escolher(achado);
    return true;
}

void Lookup::Resolver(void)
{
    if (Pendente() && !Procurar()) {
        throw ERPException(wxString::Format(L"Escolha um registro para o campo \"%s\", ou deixe-o vazio.", Nome()));
    }
}

void Lookup::Conferir(void) const
{
    if (Pendente()) {
        throw ERPException(wxString::Format(L"Escolha um registro para o campo \"%s\", ou deixe-o vazio.", Nome()));
    }
}

int Lookup::Largura(void) const
{
    int tamanho = 10; // os botoes
    for (const Edit& edit : edits) {
        tamanho += edit.largura > 0 ? edit.largura + 2 : 30;
    }
    return std::max(tamanho, 60);
}

void Lookup::Executar(int indice, const std::function<void(void)>& acao)
{
    if (ocupado) {
        return;
    }
    ocupado = true;
    try {
        acao();
    }
    catch (const ERPException& e) {
        Focar(indice);
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        Focar(indice);
    }
    ocupado = false;
}

void Lookup::ProcurarDigitado(void)
{
    const int edit = pendente;
    Executar(edit, [&] {
        if (!Procurar()) {
            Focar(edit);
        }
    });
}

void Lookup::Pesquisar(void)
{
    const int edit = EditDaPesquisa();
    Executar(edit, [this, edit] {
        Json novo = valor;
        const bool digitado = Pendente() && edits[pendente].uso == Uso::Pesquisa;
        if (funcoes.pesquisar(digitado ? edits[pendente].controle->GetValue() : wxString(), true, novo)) {
            Escolher(novo);
        }
        else if (Pendente()) {
            SetValor(valor);
        }
        Focar(edit);
    });
}

void Lookup::Cadastrar(void)
{
    const int edit = EditDaPesquisa();
    Executar(edit, [this, edit] {
        Json novo = valor;
        if (funcoes.cadastrar(novo)) {
            Escolher(novo);
        }
        Focar(edit);
    });
}

void Lookup::AoDigitar(int indice)
{
    wxTextCtrl* edit = edits[indice].controle;
    if (edit->IsEmpty()) {
        SetValor(vazio);
    }
    else if (edit->GetValue() == funcoes.texto(edits[indice].campo, valor)) {
        SetValor(valor); // voltou ao que era
        edit->SelectNone();
        edit->SetInsertionPointEnd();
    }
    else {
        pendente = indice;
    }
    Alterou();
}

void Lookup::OnSair(wxFocusEvent& event)
{
    event.Skip();
    CallAfter([this] { // o foco ainda esta mudando
        const wxWindow* foco = FindFocus();
        if (Pendente() && edicao && foco && foco != edits[pendente].controle && foco != m_btnPesquisar && foco != m_btnCadastro &&
            area->IsDescendant(const_cast<wxWindow*>(foco))) {
            ProcurarDigitado();
        }
    });
}

void Lookup::OnTecla(wxKeyEvent& event)
{
    const int tecla = event.GetKeyCode();
    if (!edicao || event.GetModifiers() != wxMOD_NONE) {
        event.Skip();
    }
    else if (tecla == WXK_F3) {
        Pesquisar();
    }
    else if (tecla == WXK_F2) {
        Cadastrar();
    }
    else if (Pendente() && (tecla == WXK_RETURN || tecla == WXK_NUMPAD_ENTER)) {
        ProcurarDigitado();
    }
    else {
        event.Skip();
    }
}

std::vector<Lookup::Edit> Lookup::EditsDaEstrutura(const Json& no)
{
    std::vector<Lookup::Edit> edits;
    for (const auto& item : Atributo(no, "campos").items()) {
        const Json& campo = item.value();
        const std::string uso = ClassEstrutura::UsoNoLookup(no, item.key());
        if (uso.empty()) {
            continue;
        }
        Lookup::Edit edit = { item.key(), NomeDoCampo(campo, item.key(), wxEmptyString), Lookup::Uso::Leitura,
            TamanhoDoAtributo(campo, "largura") };
        if (uso == "chave") {
            edit.uso = Lookup::Uso::Chave;
            if (edit.largura <= 0) {
                edit.largura = std::max(10, static_cast<int>(TextoDoAtributo(campo, "mascara").length()));
            }
        }
        else if (uso == "pesquisa") {
            edit.uso = Lookup::Uso::Pesquisa;
        }
        edits.push_back(edit);
    }
    return edits;
}

wxString Lookup::TextoDaCelula(const Json& valor, const Json& no)
{
    wxString texto;
    for (const auto& campo : valor.items()) {
        const Json& no_campo = NoDoCampo(no, campo.key());
        const wxString parte = campo.value().is_structured() ? wxString() : JSONCtrlFactory::TextoDaCelula(campo.value(), no_campo);
        if (!parte.empty() && !Marcado(no_campo, "oculto") && Atributo(no_campo, "na_tabela") != false &&
            !ClassEstrutura::EhChaveDoLookup(no, no_campo)) {
            texto += (texto.empty() ? "" : " - ") + parte;
        }
    }
    return texto;
}
