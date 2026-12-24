//fetch-backend ko http request bhejta hai
//asyn/wait-response ka asynchronously wait krta ha
//json-stringify()-javascript text ko json text banata hai
//response.json()-json response ko javascript object bnata hai
//response.ok-http request successful thi ya nahi
// sessionStorage-current browser tab mein session token store karta hai

async function apiRequest(path, method = "GET", body = null){
    const headers = {
        "Accept": "application/json"
    };

    const token = sessionStorage.getItem("aegis_token");
    if(token){
        headers["Authorization"] = "Bearer " + token;
    }

    const options = {
        method: method,
        headers: headers
    };

    if(body !== null){
        headers["Content-Type"] = "application/json";
        options.body = JSON.stringify(body);
    }

    let response;

    try{
        response = await fetch(API_BASE + path, options);
    }

    catch(error){
        throw new Error("Unable to connect to the AEGIS server.");
    }

    let data;
    try{
        data = await response.json();
    }
    catch(error){
        throw new Error("Invalid response from server.");
    }

    if(!response.ok){
        throw new Error(data.error || data.message || "Request failed.");
    }
    return data;
}

async function signup(username, password){
    return await apiRequest("/signup", "POST", {
        username: username,
        password: password
    });
}

async function login(username, password){
    const data = await apiRequest("/login", "POST", {
        username: username,
        password: password
    });

    if(typeof data.token !== "string" || !data.token){
        throw new Error("Invalid login response.");
    }

    sessionStorage.setItem("aegis_token", data.token);
    return data;
}

async function logout(){
    await apiRequest("/logout", "POST");
    sessionStorage.removeItem("aegis_token");
}

async function getCurrentUser(){
    return await apiRequest("/me");
}

async function checkServer(){
    return await apiRequest("/ping");
}

async function getStaticMap(){
    return await apiRequest("/map/static");
}

async function getDynamicMap(version = -1){
    return await apiRequest("/map?since=" + version);
}

async function reportHazard(x, y, type, severity){
    return await apiRequest("/hazard", "POST", {
        x: x,
        y: y,
        type: type,
        severity: severity
    });
}

async function confirmHazard(id, action){
    return await apiRequest("/hazard/confirm", "POST", {
        id: id,
        action: action
    });
}

async function getLeaderboard(limit = 10){
    return await apiRequest("/leaderboard?limit=" + limit);
}

async function getRoutes(startX, startY, endX, endY){
    const params = new URLSearchParams({
        startX: startX,
        startY: startY,
        endX: endX,
        endY: endY
    });
    return await apiRequest("/route?" + params.toString());
}

async function undoHazard(id){
    return await apiRequest("/hazard/undo", "POST", {
        id: id
    });
}

//search places using BST
async function getPlaceSuggestions(prefix){
    const params = new URLSearchParams({
        q: prefix
    });

    return await apiRequest("/search?" + params.toString());
}

//get area hierarchy and risk totals
async function getAreas(view = "outline"){
    const params = new URLSearchParams({
        view: view
    });

    return await apiRequest("/areas?" + params.toString());
}