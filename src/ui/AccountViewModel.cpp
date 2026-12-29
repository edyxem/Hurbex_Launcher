#include "hurbex/ui/AccountViewModel.h"

#include <RmlUi/Core/Context.h>

#include <utility>

namespace hurbex {

AccountViewModel::AccountViewModel(const Translator& tr, AccountActions actions)
    : tr_(tr), actions_(std::move(actions)) {}

bool AccountViewModel::bind(Rml::Context& context) {
    // The model of the Settings screen, one per document: every name here starts with "account_".
    Rml::DataModelConstructor ctor = context.GetDataModel("settings");
    if (!ctor) {
        return false;
    }
    ctor.Bind("account_step", &step_);
    ctor.Bind("account_email", &email_);
    ctor.Bind("account_password", &password_);
    ctor.Bind("account_code", &code_);
    ctor.Bind("account_error", &error_);
    ctor.Bind("account_notice", &notice_);
    ctor.Bind("account_signed_in_as", &signedInAs_);
    ctor.Bind("account_busy", &busy_);
    ctor.BindEventCallback("account_go_step", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (!args.empty() && !busy_) {
            go(args[0].Get<Rml::String>());
        }
    });
    ctor.BindEventCallback("account_submit", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { submit(); });
    // In a text box: Enter sends the form ("linebreak" of RmlUi's change event).
    ctor.BindEventCallback("account_typed", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>()) {
            submit();
        }
    });
    ctor.BindEventCallback("account_resend", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { resend(); });
    ctor.BindEventCallback("account_sign_out", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (actions_.signOut) {
            actions_.signOut();
        }
        refresh();
    });
    model_ = ctor.GetModelHandle();
    refresh();
    return true;
}

void AccountViewModel::changed() {
    if (!model_) {
        return;
    }
    for (const char* name : {"account_step", "account_email", "account_password", "account_code",
                             "account_error", "account_notice", "account_signed_in_as", "account_busy"}) {
        model_.DirtyVariable(name);
    }
}

void AccountViewModel::refresh() {
    signedInAs_ = actions_.email ? actions_.email() : std::string();
    password_.clear();
    if (!signedInAs_.empty()) {
        step_ = "in";
        email_.clear();
        code_.clear();
        error_.clear();
        notice_.clear();
    } else if (step_ == "in") {
        step_ = "signin";
    }
    changed();
}

void AccountViewModel::showForm(bool newAccount) {
    if (step_ != "in" && !busy_) {
        go(newAccount ? "signup" : "signin");
    }
}

void AccountViewModel::go(const Rml::String& step) {
    step_ = step;
    password_.clear();
    code_.clear();
    error_.clear();
    notice_.clear();
    changed();
}

void AccountViewModel::run(std::function<void(AccountActions::Done)> request, std::function<void()> onSuccess) {
    busy_ = true;
    error_.clear();
    notice_.clear();
    changed();
    request([this, number = ++request_, onSuccess = std::move(onSuccess)](const std::string& error) {
        if (number != request_) {
            return;
        }
        busy_ = false;
        if (error.empty()) {
            onSuccess();
        } else {
            error_ = tr_.tr("account.error_" + error);
        }
        changed();
    });
}

void AccountViewModel::submit() {
    if (busy_ || !actions_.offered) {
        return;
    }
    const std::string email = email_;
    const std::string password = password_;
    const std::string code = code_;
    const auto signedIn = [this] { refresh(); };
    if (step_ == "signin") {
        run([&](AccountActions::Done done) {
                // An address never confirmed: straight to the code, with a new one sent.
                actions_.signIn(email, password, [this, done = std::move(done)](const std::string& error) {
                    done(error);
                    if (error == "not_confirmed") {
                        go("code");
                        resend();
                    }
                });
            },
            signedIn);
    } else if (step_ == "signup") {
        run([&](AccountActions::Done done) { actions_.signUp(email, password, std::move(done)); },
            [this] {
                refresh();
                if (step_ != "in") { // the usual case: a code was sent
                    go("code");
                }
            });
    } else if (step_ == "code") {
        run([&](AccountActions::Done done) { actions_.confirm(email, code, std::move(done)); }, signedIn);
    } else if (step_ == "forgot") {
        run([&](AccountActions::Done done) { actions_.askReset(email, std::move(done)); }, [this] { go("reset"); });
    } else if (step_ == "reset") {
        run([&](AccountActions::Done done) { actions_.resetPassword(email, code, password, std::move(done)); }, signedIn);
    }
}

void AccountViewModel::resend() {
    if (busy_ || !actions_.offered) {
        return;
    }
    const std::string email = email_;
    const auto sent = [this] { notice_ = tr_.tr("account.code_sent_again"); };
    if (step_ == "reset") {
        run([&](AccountActions::Done done) { actions_.askReset(email, std::move(done)); }, sent);
    } else {
        run([&](AccountActions::Done done) { actions_.resendCode(email, std::move(done)); }, sent);
    }
}

} // namespace hurbex
