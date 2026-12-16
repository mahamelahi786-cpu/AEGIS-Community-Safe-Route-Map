const loginTab = document.getElementById("login-tab");
const signupTab = document.getElementById("signup-tab");
const formTitle = document.getElementById("form-title");
const formDescription = document.getElementById("form-description");
const submitButton = document.getElementById("submit-button");
const authForm = document.getElementById("auth-form");
const usernameInput = document.getElementById("username");
const passwordInput = document.getElementById("password");
const showPassword = document.getElementById("show-password");
const message = document.getElementById("message");
const serverStatus = document.getElementById("server-status");
const usernameError = document.getElementById("username-error");
const passwordError = document.getElementById("password-error");


let mode = "login";
function showMessage(text, type){
    message.textContent = text;
    message.className = type;
}

function clearFieldErrors(){

    usernameError.textContent = "";
    passwordError.textContent = "";

    usernameInput.classList.remove("invalid");
    passwordInput.classList.remove("invalid");

    usernameInput.removeAttribute("aria-invalid");
    passwordInput.removeAttribute("aria-invalid");
}

function validateFields(){
    clearFieldErrors();
    let valid = true;
    if(!usernameInput.value.trim()){
        usernameError.textContent = "Username is required.";
        usernameInput.classList.add("invalid");
        usernameInput.setAttribute("aria-invalid", "true");
        valid = false;
    }
    if(!passwordInput.value){
        passwordError.textContent = "Password is required.";
        passwordInput.classList.add("invalid");
        passwordInput.setAttribute("aria-invalid", "true");

        valid = false;
    }
    if(!usernameInput.value.trim()){
        usernameInput.focus();
    }
    else if(!passwordInput.value){
        passwordInput.focus();
    }
    return valid;
}

function setMode(newMode){
    mode = newMode;
    const isLogin = mode === "login";
    loginTab.classList.toggle("active", isLogin);
    signupTab.classList.toggle("active", !isLogin);

    loginTab.setAttribute("aria-pressed", String(isLogin));
    signupTab.setAttribute("aria-pressed", String(!isLogin));

    if(isLogin){
        formTitle.textContent = "Welcome back";
        formDescription.textContent = "Sign in to explore your community.";
        submitButton.textContent = "Sign in";
        passwordInput.autocomplete = "current-password";
    }
    else{
        formTitle.textContent = "Create your account";
        formDescription.textContent = "Join your community and start contributing.";
        submitButton.textContent = "Create account";
        passwordInput.autocomplete = "new-password";
    }

    passwordInput.value = "";
    passwordInput.type = "password";
    showPassword.checked = false;

    showMessage("", "");
    clearFieldErrors();
}

loginTab.addEventListener("click", function(){
    setMode("login");
});

signupTab.addEventListener("click", function(){
    setMode("signup");
});

showPassword.addEventListener("change", function(){
    if(showPassword.checked){
        passwordInput.type = "text";
    }
    else{
        passwordInput.type = "password";
    }
});

async function updateServerStatus(){
    try{
        const data = await checkServer();
        if(data.ok === true){
            serverStatus.textContent = "Server online";
            serverStatus.className = "success";
        }
        else{
            throw new Error("Health check failed");
        }
    }
    catch(error){
        serverStatus.textContent = "Server unavailable";
        serverStatus.className = "error";
    }
}

authForm.addEventListener("submit", async function(event){
    event.preventDefault();
    const username = usernameInput.value.trim();
    const password = passwordInput.value;
    showMessage("", "");
    if(!validateFields()){
        return;
    }
    submitButton.disabled = true;
    loginTab.disabled = true;
    signupTab.disabled = true;
    showMessage("Please wait...", "");
    try{
        if(mode === "signup"){
            await signup(username, password);
            setMode("login");
            showMessage("Account created. You can now sign in.", "success");
        }
        else{
            await login(username, password);
            passwordInput.value = "";
            window.location.href = "map.html";
        }
    }
    catch(error){
        showMessage(error.message, "error");
    }
    finally{
        submitButton.disabled = false;
        loginTab.disabled = false;
        signupTab.disabled = false;
    }
});

updateServerStatus();

usernameInput.addEventListener("input", function(){
    if(usernameInput.value.trim()){
        usernameError.textContent = "";
        usernameInput.classList.remove("invalid");
        usernameInput.removeAttribute("aria-invalid");
    }
});

passwordInput.addEventListener("input", function(){
    if(passwordInput.value){
        passwordError.textContent = "";
        passwordInput.classList.remove("invalid");
        passwordInput.removeAttribute("aria-invalid");
    }
});

const logoutMessage = sessionStorage.getItem("logout_message");

if(logoutMessage){
    const snackbar = document.createElement("div");
    snackbar.className = "snackbar";
    snackbar.setAttribute("role", "status");
    snackbar.textContent = logoutMessage;
    document.body.appendChild(snackbar);
    sessionStorage.removeItem("logout_message");
    setTimeout(function(){
        snackbar.remove();
    }, 4000);
}