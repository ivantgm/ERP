#include "DateTextCtrl.h"
#include "ClassException.h"
#include "FrameCalendario.h"
#include "Util.h"
#include <wx/tokenzr.h>
#include <wx/uilocale.h>
#include <algorithm>
#include <vector>

namespace {
    struct FormatoData
    {
        wxString ordem = "DMY";
        wxChar separador = '/';
    };
}

// So a ordem e o separador: um formato com o nome do mes, por exemplo, nao serve para digitar.
static FormatoData LerFormato(void)
{
    const wxString sistema = wxUILocale(wxUILocale::GetSystemLocaleId()).GetInfo(wxLOCALE_SHORT_DATE_FMT);
    FormatoData formato;
    wxString ordem;
    wxChar separador = 0;
    for (size_t i = 0; i < sistema.length(); i++) {
        const wxChar letra = sistema[i];
        if (letra == '%' && i + 1 < sistema.length()) {
            wxChar campo = sistema[++i];
            if ((campo == '-' || campo == '#' || campo == 'E' || campo == 'O') && i + 1 < sistema.length()) {
                campo = sistema[++i];
            }
            const wxChar parte = campo == 'd' || campo == 'e' ? 'D' : campo == 'm' || campo == 'b' || campo == 'B' ? 'M' :
                campo == 'y' || campo == 'Y' ? 'Y' : 0;
            if (parte && !ordem.Contains(parte)) {
                ordem += parte;
            }
        }
        else if (!separador && !ordem.empty() && (letra == '/' || letra == '-' || letra == '.')) {
            separador = letra;
        }
    }
    if (ordem.length() == 3) {
        formato.ordem = ordem;
        formato.separador = separador ? separador : wxChar('/');
    }
    return formato;
}

static const FormatoData& Formato(void)
{
    static const FormatoData formato = LerFormato();
    return formato;
}

static wxString Montar(const wxString& dia, const wxString& mes, const wxString& ano)
{
    wxString texto;
    for (const wxUniChar parte : Formato().ordem) {
        texto += (texto.empty() ? wxString() : wxString(Formato().separador)) + (parte == 'D' ? dia : parte == 'M' ? mes : ano);
    }
    return texto;
}

wxString DateTextCtrl::Modelo(void)
{
    return Montar("dd", "mm", "aaaa");
}

wxString DateTextCtrl::DataParaTexto(const wxDateTime& data)
{
    return data.IsValid() ? data.Format(Montar("%d", "%m", "%Y")) : wxString();
}

// Separa o que foi digitado em partes, na ordem em que estao; "ordem" diz o que e cada uma.
static std::vector<wxString> Separar(const wxString& texto, wxString& ordem)
{
    std::vector<wxString> partes;
    for (const wxString& parte : wxStringTokenize(texto, "/-. ")) {
        partes.push_back(parte);
    }
    ordem = Formato().ordem;
    if (partes.size() == 1) { // sem os sinais
        const wxString digitos = partes[0];
        const size_t tamanho = digitos.length();
        if (tamanho <= 2) {
            ordem = "D";
            return partes;
        }
        if (tamanho == 4) {
            ordem.Replace("Y", "");
        }
        else if (tamanho != 6 && tamanho != 8) {
            return {};
        }
        partes.clear();
        size_t inicio = 0;
        for (const wxUniChar parte : ordem) {
            const size_t quantos = parte == 'Y' && tamanho == 8 ? 4 : 2;
            partes.push_back(digitos.Mid(inicio, quantos));
            inicio += quantos;
        }
    }
    else if (partes.size() == 2) {
        ordem.Replace("Y", "");
    }
    else if (partes.size() == 3 && partes[0].length() == 4) {
        ordem = "YMD";
    }
    else if (partes.size() == 3 && partes[2].length() == 4 && ordem[0] == 'Y') {
        ordem = "DMY";
    }
    return partes;
}

wxDateTime DateTextCtrl::TextoParaData(const wxString& texto)
{
    const wxString limpo = texto.Strip(wxString::both);
    if (limpo.empty()) {
        return wxInvalidDateTime;
    }
    wxString ordem;
    const std::vector<wxString> partes = Separar(limpo, ordem);
    const wxDateTime hoje = wxDateTime::Today();
    int dia = 0, mes = hoje.GetMonth() + 1, ano = hoje.GetYear();
    bool valida = partes.size() == ordem.length();
    for (size_t i = 0; valida && i < partes.size(); i++) {
        const wxString& parte = partes[i];
        const bool do_ano = ordem[i] == 'Y';
        int& numero = do_ano ? ano : ordem[i] == 'M' ? mes : dia;
        valida = std::all_of(parte.begin(), parte.end(), [](const wxUniChar& letra) { return letra >= '0' && letra <= '9'; }) &&
            (do_ano ? parte.length() == 2 || parte.length() == 4 : parte.length() <= 2) && parte.ToInt(&numero);
        if (valida && do_ano && parte.length() == 2) { // ate 20 anos a frente; depois disso, e do seculo passado
            ano += ano + 2000 > hoje.GetYear() + 20 ? 1900 : 2000;
        }
    }
    if (!valida || ano < 1000 || mes < 1 || mes > 12 || dia < 1 ||
        dia > wxDateTime::GetNumberOfDays(static_cast<wxDateTime::Month>(mes - 1), ano)) {
        throw ERPException(L"Data inválida");
    }
    return wxDateTime(static_cast<wxDateTime::wxDateTime_t>(dia), static_cast<wxDateTime::Month>(mes - 1), ano);
}

wxString DateTextCtrl::TextoParaBusca(const wxString& texto)
{
    wxArrayString partes = wxStringTokenize(texto, "/-.");
    for (wxString& parte : partes) {
        parte = parte.length() == 1 ? "0" + parte : parte;
    }
    if (partes.size() < 2 || partes[0].length() == 4) {
        return wxJoin(partes, '-', 0);
    }
    const wxString& ordem = Formato().ordem;
    const bool com_ano = partes.size() == 3 || partes[1].length() == 4;
    if (partes.size() == 3 && ordem == "MDY") {
        return partes[2] + "-" + partes[0] + "-" + partes[1];
    }
    if (ordem != "DMY" && !(com_ano && partes.back().length() == 4)) {
        return wxJoin(partes, '-', 0);
    }
    std::reverse(partes.begin(), partes.end());
    return wxJoin(partes, '-', 0);
}

wxDateTime DateTextCtrl::DataDoJson(const wxString& texto)
{
    wxDateTime data;
    wxString::const_iterator fim;
    if (data.ParseISODate(texto.Left(10))) {
        return data;
    }
    if (texto.length() == 10 && data.ParseFormat(texto, "%d/%m/%Y", &fim) && fim == texto.end()) {
        return data;
    }
    return wxInvalidDateTime;
}

wxString DateTextCtrl::TextoDaCelula(const Json& valor)
{
    const wxString texto = TextoDoJson(valor);
    const wxDateTime data = DataDoJson(texto);
    return data.IsValid() ? DataParaTexto(data) + texto.Mid(10) : texto;
}

void DateTextCtrl::Focar(void)
{
    SetFocus();
    SelectAll();
}

DateTextCtrl::DateTextCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : wxTextCtrl(parent, wxID_ANY), JSONCtrl(campo, valor)
{
    SetMinSize(wxSize(GetSizeFromText(wxString('0', DIGITOS)).x, -1));
    Criar();
    Preencher(valor);
}

DateTextCtrl::DateTextCtrl(wxWindow* parent) : wxTextCtrl(parent, wxID_ANY)
{
    Criar();
}

// O que nao for uma data aparece como esta nos dados.
void DateTextCtrl::Preencher(const Json& valor)
{
    const wxString texto = TextoDoJson(valor);
    const wxDateTime data = DataDoJson(texto);
    ChangeValue(data.IsValid() ? DataParaTexto(data) : texto);
}

wxString DateTextCtrl::Texto(void) const
{
    try {
        const wxDateTime data = Data();
        return data.IsValid() ? data.FormatISODate() : wxString();
    }
    catch (const ERPException&) {
        return GetValue();
    }
}

void DateTextCtrl::Conferir(void) const
{
    if (Mudou()) { // a que ja estava gravada, mesmo errada, nao impede de alterar o resto
        Data();
    }
}

DateTextCtrl::Json DateTextCtrl::Ler(void) const
{
    const wxDateTime data = Data();
    const wxString original = TextoDoJson(Gravado());
    if (!data.IsValid()) {
        return SemValor();
    }
    return (original.Contains("/") ? data.Format("%d/%m/%Y") : data.FormatISODate() + original.Mid(10)).utf8_string();
}

void DateTextCtrl::Criar(void)
{
    Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Alterou(); });
    SetMaxLength(10);
    SetHint(Modelo());
    SetToolTip(L"A: data de hoje\nC: calendário");
    Bind(wxEVT_CHAR, &DateTextCtrl::OnTecla, this);
    Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
        if (IsEditable()) {
            Formatar();
        }
        event.Skip();
    });
}

void DateTextCtrl::Formatar(void)
{
    const wxString gravado = TextoDoJson(Gravado());
    if (!gravado.empty() && GetValue() == gravado && !DataDoJson(gravado).IsValid()) {
        return; // o que ja estava gravado errado aparece como esta, sem virar outra data
    }
    try {
        const wxString formatado = DataParaTexto(Data());
        if (formatado != GetValue()) {
            ChangeValue(formatado);
        }
    }
    catch (const ERPException&) {
        // Continua como foi digitada, para a pessoa corrigir.
    }
}

void DateTextCtrl::Digitar(const wxDateTime& data)
{
    SetValue(DataParaTexto(data));
    SelectAll();
}

void DateTextCtrl::AbrirCalendario(void)
{
    wxDateTime atual;
    try {
        atual = Data();
    }
    catch (const ERPException&) {
        // Abre no dia de hoje.
    }
    FrameCalendario calendario(this, atual.IsValid() ? atual : wxDateTime::Today());
    const bool escolheu = calendario.ShowModal() == wxID_OK;
    SetFocus();
    if (escolheu) {
        Digitar(calendario.Data());
    }
}

void DateTextCtrl::OnTecla(wxKeyEvent& event)
{
    const wxChar tecla = event.GetUnicodeKey();
    if (!IsEditable() || event.HasModifiers() || !wxIsalpha(tecla)) {
        event.Skip();
    }
    else if (tecla == 'a' || tecla == 'A') {
        Digitar(wxDateTime::Today());
    }
    else if (tecla == 'c' || tecla == 'C') {
        CallAfter([this] { AbrirCalendario(); });
    }
    // As outras letras nao fazem parte de uma data.
}
