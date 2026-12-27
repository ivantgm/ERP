#include "JSONCtrl.h"
#include "ClassException.h"
#include "Util.h"

using Json = JSONCtrl::Json;

static const Json SEM_ESTRUTURA;

const Json& Atributo(const Json& no, const char* nome)
{
    return no.is_object() && no.contains(nome) ? no[nome] : SEM_ESTRUTURA;
}

wxString TextoDoAtributo(const Json& no, const char* nome)
{
    const Json& valor = Atributo(no, nome);
    return valor.is_string() ? wxString::FromUTF8(valor.get<std::string>()) : wxString();
}

int TamanhoDoAtributo(const Json& no, const char* nome)
{
    const Json& valor = Atributo(no, nome);
    return valor.is_number() ? valor.get<int>() : 0;
}

bool Marcado(const Json& no, const char* nome)
{
    return Atributo(no, nome) == true;
}

const Json& NoDoCampo(const Json& no, const std::string& chave)
{
    return Atributo(Atributo(no, "campos"), chave.c_str());
}

wxString NomeDoCampo(const Json& no, const std::string& chave, const wxString& prefixo)
{
    const wxString caption = TextoDoAtributo(no, "caption");
    return caption.empty() ? prefixo + wxString::FromUTF8(chave) : caption;
}

JSONCtrl::JSONCtrl(void) : campo{ &SEM_ESTRUTURA, wxEmptyString }
{
}

Json JSONCtrl::LerValor(void) const
{
    if (Requerido() && Editavel() && Vazio()) {
        throw ERPException(wxString::Format(L"Preencha o campo \"%s\".", Nome()));
    }
    if (Editavel()) {
        Conferir(); // as regras da estrutura valem mesmo para o que nao mudou
    }
    return Mudou() ? Ler() : gravado;
}

void JSONCtrl::Confirmar(const Json& valor)
{
    gravado = valor;
    Formatar();
    inicial = Texto();
}

bool JSONCtrl::Editavel(void) const
{
    const Json& editavel = Atributo(No(), "editavel");
    return !bloqueado && !Marcado(No(), "auto_incremento") && (!editavel.is_boolean() || editavel.get<bool>());
}

void JSONCtrl::Alterou(void)
{
    if (ao_alterar) {
        ao_alterar();
    }
}

void JSONCtrl::ConferirTamanho(const wxString& texto) const
{
    const int minimo = TamanhoDoAtributo(No(), "tamanho_minimo");
    const int maximo = TamanhoDoAtributo(No(), "tamanho_maximo");
    const int tamanho = static_cast<int>(texto.length());
    if (tamanho < minimo && (tamanho > 0 || minimo == 1)) { // vazio, quem confere e "requerido"
        throw ERPException(minimo == 1 ? wxString::Format(L"Preencha o campo \"%s\".", Nome())
            : wxString::Format(L"O campo \"%s\" precisa ter pelo menos %d caracteres.", Nome(), minimo));
    }
    if (maximo > 0 && tamanho > maximo) {
        throw ERPException(wxString::Format(L"O campo \"%s\" pode ter no máximo %d caracteres.", Nome(), maximo));
    }
}

// Registro excluido, ou sem o bit que o campo pede, so aparece se ja for o valor dele.
Json JSONCtrl::Opcoes(const wxString& valor) const
{
    Json opcoes = Json::array();
    for (const Json& opcao : Atributo(No(), "opcoes")) {
        if ((!Marcado(opcao, "excluido") && !Marcado(opcao, "fora")) || TextoDoAtributo(opcao, "valor") == valor) {
            opcoes.push_back(opcao);
        }
    }
    return opcoes;
}

wxString JSONCtrl::CaptionDaOpcao(const Json& valor, const Json& no)
{
    const wxString texto = TextoDoJson(valor);
    for (const Json& opcao : Atributo(no, "opcoes")) {
        if (TextoDoAtributo(opcao, "valor") == texto) {
            return TextoDoAtributo(opcao, "caption");
        }
    }
    return texto;
}

Json JSONCtrl::ComoNosDados(const wxString& texto) const
{
    if (gravado.is_number()) {
        const Json numero = Json::parse(texto.utf8_string(), nullptr, false);
        if (numero.is_number()) {
            return numero;
        }
    }
    if (gravado.is_boolean() && (texto == TextoDoJson(true) || texto == TextoDoJson(false))) {
        return texto == TextoDoJson(true);
    }
    return texto.utf8_string();
}
