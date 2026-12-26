let staticMap = null;
let dynamicMap = null;
let selectedClusterKey = null;

let mapVersion = -1;
let selectedCell = null;

let cellButtons = [];
let focusedCellIndex = -1;

let pollingTimer = null;
let refreshSeconds = 2;

let currentUser = null;
let requestInProgress = false;

let routeStart = null;
let routeEnd = null;
let routeData = null;
let routeRequestId = 0;
let routeLoading = false;

const startSearch = document.getElementById("start-search");
const endSearch = document.getElementById("end-search");

const startSuggestions = document.getElementById("start-suggestions");
const endSuggestions = document.getElementById("end-suggestions");

const startSearchState = {
    timer: null,
    requestId: 0
};

const endSearchState = {
    timer: null,
    requestId: 0
};

let areaView = "outline";
let areaRequestId = 0;
let loadedAreaVersion = -1;
const areaNames = new Map();
const landmarkNames = new Map();

let selectedCategory = null;

const locationCategories = document.getElementById("location-categories");
const categoryLocations = document.getElementById("category-locations");
const exploreStatus = document.getElementById("explore-status");

const landmarkCategories = [
    {name: "Hospitals", keyword: "hospital", icon: "🏥"},
    {name: "Markets", keyword: "market", icon: "🛒"},
    {name: "Parks", keyword: "park", icon: "🌳"},
    {name: "Schools", keyword: "school", icon: "🏫"},
    {name: "Pharmacies", keyword: "pharmacy", icon: "💊"},
    {name: "Mosques", keyword: "mosque", icon: "🕌"},
    {name: "Police", keyword: "police", icon: "👮"},
    {name: "Cafes", keyword: "cafe", icon: "☕"},
    {name: "Bus Stops", keyword: "bus stop", icon: "🚌"},
    {name: "Libraries", keyword: "library", icon: "📚"},
    {name: "Shopping", keyword: "shopping", icon: "🛍️"}
];

let insightRequestId = 0;
let nearbyRequestId = 0;
let loadedInsightVersion = -1;
let loadedNearbyKey = "";

let selectedHazardId = null;
let hazardHistoryRequestId = 0;
let myHistoryRequestId = 0;

let loadedHazardHistoryKey = "";
let loadedMyHistoryKey = "";
const confirmedHazardIds = new Set();
const fixedHazardIds = new Set();

const hazardDetailsPanel = document.getElementById("hazard-details-panel");
const selectedHazardDetails = document.getElementById("selected-hazard-details");
const hazardHistoryOrder = document.getElementById("hazard-history-order");
const hazardHistoryStatus = document.getElementById("hazard-history-status");
const hazardHistoryList = document.getElementById("hazard-history-list");
const closeHazardDetailsButton = document.getElementById("close-hazard-details");

const myHistoryOrder = document.getElementById("my-history-order");
const myHistoryStatus = document.getElementById("my-history-status");
const myReportHistory = document.getElementById("my-report-history");
const myVoteHistory = document.getElementById("my-vote-history");

const nearbySteps = document.getElementById("nearby-steps");
const nearbyStatus = document.getElementById("nearby-status");
const nearbyList = document.getElementById("nearby-list");

const hotZonesStatus = document.getElementById("hotzones-status");
const hotZonesList = document.getElementById("hotzones-list");

const dangerStatus = document.getElementById("danger-status");
const dangerList = document.getElementById("danger-list");

const hazardSort = document.getElementById("hazard-sort");
const sortedHazardsStatus = document.getElementById("sorted-hazards-status");
const sortedHazardsList = document.getElementById("sorted-hazards-list");

const areaList = document.getElementById("area-list");
const areaStatus = document.getElementById("area-status");

const areaOutlineButton = document.getElementById("area-outline-button");
const areaLevelsButton = document.getElementById("area-levels-button");

const setStartButton = document.getElementById("set-start-button");
const setEndButton = document.getElementById("set-end-button");
const compareRoutesButton = document.getElementById("compare-routes-button");
const clearRouteButton = document.getElementById("clear-route-button");

const routeMessage = document.getElementById("route-message");
const routeResults = document.getElementById("route-results");

const cityGrid = document.getElementById("city-grid");
const staleMapWarning = document.getElementById("stale-map-warning");
const locationDetails = document.getElementById("location-details");
const hazardList = document.getElementById("hazard-list");

const reportForm = document.getElementById("report-form");
const reportButton = document.getElementById("report-button");
const reportLocation = document.getElementById("report-location");
const hazardType = document.getElementById("hazard-type");
const hazardSeverity = document.getElementById("hazard-severity");

const mapMessage = document.getElementById("map-message");
const reportMessage = document.getElementById("report-message");
let reportMessageTimer = null;
const undoButton = document.getElementById("undo-button");
const undoDetails = document.getElementById("undo-details");
const undoMessage = document.getElementById("undo-message");
const reportsRemaining = document.getElementById("reports-remaining");
const userReputation = document.getElementById("user-reputation");

function updateUndoControls(){
    if(!currentUser || !dynamicMap){
        undoButton.disabled = true;
        undoDetails.textContent = "Undo unavailable. User or map data unavailable.";
        reportsRemaining.textContent = "Reports remaining: --";
        userReputation.textContent = "Reputation: --";
        return;
    }

    reportsRemaining.textContent = "Reports remaining: " + currentUser.reportsLeft;
    userReputation.textContent = "Reputation: " + currentUser.reputation + " pts";

    const target = currentUser.undoTarget;

    undoButton.disabled = !target || requestInProgress || (dynamicMap.lockMode && currentUser.role !== "admin");

    if(!target){
        undoDetails.textContent = "No eligible report available to undo.";
        return;
    }

    undoDetails.textContent = `Latest report #${target.id} at (${target.x}, ${target.y}), severity ${target.severity}`;
}

async function refreshCurrentUser(){
    try{
        currentUser = await getCurrentUser();

        document.getElementById("current-user").textContent = currentUser.username;

        updateUndoControls();
    }
    catch(error){
        currentUser = null;
        updateUndoControls();
        throw error;
    }
}

function updateRouteControls(){
    const canSelect = selectedCell !== null && dynamicMap !== null;

    setStartButton.disabled = !canSelect;
    setEndButton.disabled = !canSelect;

    startSearch.disabled = !dynamicMap;
    endSearch.disabled = !dynamicMap;

    setStartButton.textContent = routeStart ? "Change Start to Selected Cell" : "Set Selected Cell as Start";

    setEndButton.textContent = routeEnd ? "Change Destination to Selected Cell" : "Set Selected Cell as Destination";

    compareRoutesButton.disabled = !routeStart || !routeEnd || !dynamicMap || routeLoading;

    document.getElementById("route-start-label").textContent = routeStart ?
        `${routeStart.name || "Cell"} (${routeStart.x}, ${routeStart.y})` : "Not selected";

    document.getElementById("route-end-label").textContent = routeEnd ?
        `${routeEnd.name || "Cell"} (${routeEnd.x}, ${routeEnd.y})` : "Not selected";
}

function clearRouteHighlights(){
    for(const button of cellButtons){
        button.classList.remove(
            "route-shortest",
            "route-safest",
            "route-start",
            "route-end"
        );
        button.removeAttribute("data-route");
    }
}

function invalidateRoute(message = ""){
    routeRequestId++;
    routeLoading = false;
    routeData = null;
    routeResults.hidden = true;
    clearRouteHighlights();
    drawRoutes();
    showMessage(routeMessage, message);
    updateRouteControls();
}

//get actual name of selected map cell
function getCellLocationName(x, y){
    const index = getCellIndex(x, y);

    if(staticMap.terrain[index] === 2){
        return landmarkNames.get(x + ":" + y) || "Landmark";
    }

    return areaNames.get(staticMap.street[index]) || "Road";
}

function setRoutePoint(isStart, place = null){
    if(!dynamicMap || !staticMap){
        return;
    }

    const source = place || selectedCell;

    if(!source){
        return;
    }

    const x = source.x;
    const y = source.y;

    if(!Number.isInteger(x) || !Number.isInteger(y) || x < 0 || y < 0 || x >= staticMap.width || y >= staticMap.height){
        return;
    }

    if(staticMap.terrain[getCellIndex(x, y)] === 0){
        return;
    }

    const point = {
        x: x,
        y: y,
        name: place ? place.name : getCellLocationName(x, y)
    };

    if(isStart){
        routeStart = point;
        startSearch.value = point.name;
    }
    else{
        routeEnd = point;
        endSearch.value = point.name;
    }

    clearPlaceSuggestions(isStart);
    invalidateRoute();
}

function clearRoute(){
    routeStart = null;
    routeEnd = null;

    startSearch.value = "";
    endSearch.value = "";

    clearPlaceSuggestions(true);
    clearPlaceSuggestions(false);

    invalidateRoute();
}


//clear old suggestions and pending requests
function clearPlaceSuggestions(isStart){
    const state = isStart ? startSearchState : endSearchState;
    const container = isStart ? startSuggestions : endSuggestions;

    clearTimeout(state.timer);
    state.requestId++;

    container.replaceChildren();
    container.hidden = true;
}

//show matching streets and landmarks
function renderPlaceSuggestions(results, isStart){
    const container = isStart ? startSuggestions : endSuggestions;

    container.replaceChildren();
    container.hidden = false;

    if(results.length === 0){
        container.textContent = "No matching places found.";
        return;
    }

    for(const place of results){

        const button = document.createElement("button");
        button.type = "button";
        button.className = "place-suggestion";

        const name = document.createElement("strong");
        name.textContent = place.name;

        const details = document.createElement("span");

        const type = place.kind === 4 ? "Landmark" : "Street";

        details.textContent = `${type} (${place.x}, ${place.y})`;

        button.append(name, details);

        button.addEventListener("click", function(){
            setRoutePoint(isStart, place);
        });

        container.appendChild(button);
    }
}

//search after user stops typing
function schedulePlaceSearch(isStart){
    const input = isStart ? startSearch : endSearch;
    const container = isStart ? startSuggestions : endSuggestions;
    const state = isStart ? startSearchState : endSearchState;
    clearPlaceSuggestions(isStart);
    const prefix = input.value.trim();
    if(!prefix || !dynamicMap){
        return;
    }

    const requestId = state.requestId;

    container.hidden = false;
    container.textContent = "Searching...";

    state.timer = setTimeout(async function(){
        try{
            const data = await getPlaceSuggestions(prefix);

            if(requestId !== state.requestId || !dynamicMap){
                return;
            }

            if(!Array.isArray(data.results)){
                throw new Error("Invalid search results.");
            }

            renderPlaceSuggestions(data.results, isStart);
        }
        catch(error){
            if(requestId !== state.requestId || !dynamicMap){
                return;
            }

            container.textContent = error.message;
        }

    }, 250);
}


function drawRoutes(){
    clearRouteHighlights();
    if(routeData){
        for(const cell of routeData.shortest.path){
            const index = getCellIndex(cell.x, cell.y);
            cellButtons[index].classList.add("route-shortest");
            cellButtons[index].dataset.route = "B";
        }
        for(const cell of routeData.safest.path){
            const index = getCellIndex(cell.x, cell.y);
            const button = cellButtons[index];

            button.classList.add("route-safest");

            button.dataset.route = button.classList.contains("route-shortest") ? "B/G" : "G";
        }
    }

    if(routeStart){
        const index = getCellIndex(routeStart.x, routeStart.y);
        cellButtons[index].classList.add("route-start");
        cellButtons[index].dataset.route = "S";
    }

    if(routeEnd){

        const index = getCellIndex(routeEnd.x, routeEnd.y);
        const button = cellButtons[index];
        button.classList.add("route-end");
        button.dataset.route = button.classList.contains("route-start") ? "S/D" : "D";
    }
}

function renderRouteResults(data){

    document.getElementById("shortest-steps").textContent = "Steps: " + data.shortest.steps;

    document.getElementById("shortest-risk").textContent = "Maximum risk: " + data.shortest.maxRisk;

    document.getElementById("shortest-hazards").textContent = "Reported hazards: " + data.shortest.hazardIds.length;

    document.getElementById("safest-steps").textContent = "Steps: " + data.safest.steps;

    document.getElementById("safest-risk").textContent = "Maximum risk: " + data.safest.maxRisk;

    document.getElementById("safest-hazards").textContent = "Reported hazards: " + data.safest.hazardIds.length;
    routeResults.hidden = false;

    showMessage(routeMessage, data.warning || "Routes calculated successfully.", Boolean(data.warning));
}

function getCellIndex(x, y){
    return y * staticMap.width + x;
}

//update keyboard focus on map
function setMapFocus(index, moveFocus = true){
    if(index < 0 || index >= cellButtons.length || cellButtons[index].disabled){
        return;
    }

    if(focusedCellIndex >= 0 && cellButtons[focusedCellIndex]){
        cellButtons[focusedCellIndex].tabIndex = -1;
    }

    focusedCellIndex = index;
    cellButtons[index].tabIndex = 0;

    if(moveFocus){
        cellButtons[index].focus();
    }
}

//navigate map using arrow keys
function handleMapKeydown(event, x, y){
    let dx = 0;
    let dy = 0;

    if(event.key === "ArrowUp"){
        dy = -1;
    }
    else if(event.key === "ArrowDown"){
        dy = 1;
    }
    else if(event.key === "ArrowLeft"){
        dx = -1;
    }
    else if(event.key === "ArrowRight"){
        dx = 1;
    }
    else{
        return;
    }

    event.preventDefault();

    let nextX = x + dx;
    let nextY = y + dy;

    while(nextX >= 0 && nextX < staticMap.width && nextY >= 0 && nextY < staticMap.height){
        const index = getCellIndex(nextX, nextY);

        if(!cellButtons[index].disabled){
            setMapFocus(index);
            return;
        }

        nextX += dx;
        nextY += dy;
    }
}

function getTerrainName(terrain){
    if(terrain === 0){
        return "Building";
    }
    if(terrain === 1){
        return "Road";
    }
    if(terrain === 2){
        return "Landmark";
    }

    return "Unknown";
}

function getTerrainClass(terrain){
    if(terrain === 0){
        return "building";
    }
    if(terrain === 1){
        return "road";
    }
    if(terrain === 2){
        return "landmark";
    }

    return "";
}

function isValidRoute(route, start, end){

    if(!route || route.found !== true || !Array.isArray(route.path) || !Array.isArray(route.hazardIds) || route.path.length === 0 || route.steps !== route.path.length - 1 || !Number.isInteger(route.maxRisk) || route.maxRisk < 0){
        return false;
    }

    for(let i = 0; i < route.path.length; i++){
        const cell = route.path[i];
        if(!cell || !Number.isInteger(cell.x) || !Number.isInteger(cell.y) || cell.x < 0 || cell.x >= staticMap.width || cell.y < 0 || cell.y >= staticMap.height){
            return false;
        }

        const index = getCellIndex(cell.x, cell.y);
        if(staticMap.terrain[index] === 0){
            return false;
        }

        if(i > 0){
            const previous = route.path[i - 1];
            const distance = Math.abs(cell.x - previous.x) + Math.abs(cell.y - previous.y);

            if(distance !== 1){
                return false;
            }
        }
    }

    const first = route.path[0];
    const last = route.path[route.path.length - 1];

    return first.x === start.x && first.y === start.y && last.x === end.x && last.y === end.y;
}

async function compareRoutes(){
    if(!routeStart || !routeEnd || !dynamicMap || routeLoading){
        return;
    }

    if(routeStart.x === routeEnd.x && routeStart.y === routeEnd.y){
        showMessage(routeMessage, "Start and destination are the same. Please choose a different destination.", true);
        return;
    }

    if(previewMode){
        showMessage(routeMessage, "Live route calculation requires the backend.", true);
        return;
    }

    invalidateRoute();

    const requestId = ++routeRequestId;
    const requestedVersion = mapVersion;

    const start = {...routeStart};
    const end = {...routeEnd};

    routeLoading = true;

    updateRouteControls();
    showMessage(routeMessage, "Calculating routes...");

    try{

        const data = await getRoutes(
            start.x, start.y,
            end.x, end.y
        );

        if(requestId !== routeRequestId || requestedVersion !== mapVersion){
            return;
        }

        if(data.ok !== true){
            throw new Error(data.error || "Route calculation failed.");
        }

        if(!isValidRoute(data.shortest, start, end) || !isValidRoute(data.safest, start, end)){
            throw new Error("Invalid route response.");
        }

        routeData = data;

        drawRoutes();
        renderRouteResults(data);
    }
    catch(error){

        if(requestId === routeRequestId){
            showMessage(routeMessage, error.message, true);
        }
    }
    finally{

        if(requestId === routeRequestId){
            routeLoading = false;
            updateRouteControls();
        }
    }
}

function getRiskClass(risk){
    if(risk <= 0){
        return "";
    }
    if(risk <= 2){
        return "risk-low";
    }
    if(risk <= 4){
        return "risk-medium";
    }

    return "risk-high";
}

function showMessage(element, message, isError = false){
    element.textContent = message;
    element.className = isError ? "error" : "success";
}

//clear previous report message
function clearReportMessage(){
    clearTimeout(reportMessageTimer);
    reportMessageTimer = null;
    showMessage(reportMessage, "");
}

//store area and landmark names for quick lookup
function updateAreaNames(areas){
    areaNames.clear();
    landmarkNames.clear();

    for(const area of areas){
        areaNames.set(area.id, area.name);

        if(area.kind === 4){
            const key = area.x + ":" + area.y;
            landmarkNames.set(key, area.name);
        }
    }
}

//get area name using its ID
function getAreaName(id){
    if(areaNames.has(id)){
        return areaNames.get(id);
    }

    return "Unknown (ID: " + id + ")";
}

//get landmark name using coordinates
function getLandmarkName(x, y){
    const key = x + ":" + y;
    if(landmarkNames.has(key)){
        return landmarkNames.get(key);
    }

    return "Unknown landmark";
}

//get icon according to landmark name
function getLandmarkIcon(x, y){
    const name = (landmarkNames.get(x + ":" + y) || "").toLowerCase();
    if(name.includes("market")){
        return "🛒";
    }
    else if(name.includes("hospital")){
        return "🏥";
    }
    else if(name.includes("shopping")){
        return "🛍️";
    }
    else if(name.includes("pharmacy")){
        return "💊";
    }
    else if(name.includes("park")){
        return "🌳";
    }
    else if(name.includes("school")){
        return "🏫";
    }
    else if(name.includes("mosque")){
        return "🕌";
    }
    else if(name.includes("police")){
        return "👮";
    }
    else if(name.includes("cafe")){
        return "☕";
    }
    else if(name.includes("bus stop")){
        return "🚌";
    }
    else if(name.includes("library")){
        return "📚";
    }

    return "L";
}

//update landmark icons after loading names
function updateLandmarkIcons(){
    if(!staticMap || !dynamicMap){
        return;
    }

    for(let i = 0; i < cellButtons.length; i++){
        if(staticMap.terrain[i] !== 2){
            continue;
        }

        const button = cellButtons[i];
        const x = i % staticMap.width;
        const y = Math.floor(i / staticMap.width);

        if(!button.querySelector(".hazard-marker")){
            button.textContent = getLandmarkIcon(x, y);
        }

        const description = button.getAttribute("aria-label");
        const name = landmarkNames.get(x + ":" + y);

        if(name && description){
            const updatedDescription = description.replace(
                "Landmark at (",
                name + " at ("
            );

            button.setAttribute("aria-label", updatedDescription);
            button.title = updatedDescription;
        }
    }
}

//find landmarks belonging to selected category
function getCategoryLocations(category){
    const locations = [];
    for(const [key, name] of landmarkNames){
        if(name.toLowerCase().includes(category.keyword)){
            const coordinates = key.split(":");

            locations.push({
                name: name,
                x: Number(coordinates[0]),
                y: Number(coordinates[1])
            });
        }
    }

    return locations;
}

//select and display landmark on map
function exploreLocation(place){
    if(!staticMap || !dynamicMap){
        return;
    }

    const index = getCellIndex(place.x, place.y);
    const button = cellButtons[index];

    if(!button || button.disabled){
        return;
    }

    selectCell(place.x, place.y);
    setMapFocus(index, false);

    button.focus({preventScroll: true});

    button.scrollIntoView({
        behavior: "auto",
        block: "center",
        inline: "center"
    });
}

//display locations of selected category
function renderCategoryLocations(){
    categoryLocations.replaceChildren();

    if(!dynamicMap){
        exploreStatus.textContent = "Locations currently unavailable.";
        return;
    }

    if(selectedCategory === null){
        exploreStatus.textContent = "Choose a location category.";
        return;
    }

    const category = landmarkCategories[selectedCategory];
    const locations = getCategoryLocations(category);

    exploreStatus.textContent = locations.length + (locations.length === 1 ? " location found" : " locations found");
    for(const place of locations){
        const button = document.createElement("button");

        button.type = "button";
        button.className = "category-location-button";
        button.textContent = category.icon + " " + place.name;

        button.addEventListener("click", function(){
            exploreLocation(place);
        });

        categoryLocations.appendChild(button);
    }
}

//display available location categories
function renderLocationCategories(){
    locationCategories.replaceChildren();

    if(!dynamicMap){
        renderCategoryLocations();
        return;
    }

    for(let i = 0; i < landmarkCategories.length; i++){
        const category = landmarkCategories[i];
        const locations = getCategoryLocations(category);

        const button = document.createElement("button");
        button.type = "button";
        button.className = "location-category-button";
        button.disabled = locations.length === 0;

        button.setAttribute("aria-pressed", String(selectedCategory === i));

        const icon = document.createElement("span");
        icon.className = "category-icon";
        icon.textContent = category.icon;
        icon.setAttribute("aria-hidden", "true");

        const name = document.createElement("strong");
        name.textContent = category.name;

        const count = document.createElement("small");
        count.textContent = locations.length + (locations.length === 1 ? " location" : " locations");

        button.append(icon, name, count);

        button.addEventListener("click", function(){
            if(selectedCategory === i){
                selectedCategory = null;
            }
            else{
                selectedCategory = i;
            }

            for(let j = 0; j < locationCategories.children.length; j++){
                locationCategories.children[j].setAttribute("aria-pressed", String(selectedCategory === j));
            }

            renderCategoryLocations();
        });

        locationCategories.appendChild(button);
    }

    renderCategoryLocations();
}

function renderStaticMap(){
    cityGrid.replaceChildren();
    cellButtons = [];
    focusedCellIndex = -1;
    cityGrid.style.gridTemplateColumns = `repeat(${staticMap.width}, minmax(24px, 1fr))`;

    for(let y = 0; y < staticMap.height; y++){
        for(let x = 0; x < staticMap.width; x++){
            const index = getCellIndex(x, y);
            const terrain = staticMap.terrain[index];
            const button = document.createElement("button");
            button.type = "button";
            button.className = "map-cell " + getTerrainClass(terrain);

            button.setAttribute(
                "aria-label",
                getTerrainName(terrain) + " at (" + x + ", " + y + ")"
            );

            button.title = getTerrainName(terrain) +
                " (" + x + ", " + y + ")";

            if(terrain === 0){
                button.disabled = true;
            }

            else{
                button.setAttribute("aria-pressed", "false");
                button.tabIndex = -1;

                button.addEventListener("focus", function(){
                    setMapFocus(index, false);
                });

                button.addEventListener("keydown", function(event){
                    handleMapKeydown(event, x, y);
                });

                button.addEventListener("click", function(){
                    setMapFocus(index, false);
                    selectCell(x, y);
                });
            }

            if(terrain === 2){
                button.textContent =
                (x, y);
            }

            cityGrid.appendChild(button);
            cellButtons.push(button);
        }
    }

    const firstIndex = cellButtons.findIndex(function(button){
        return !button.disabled;
    });

    if(firstIndex !== -1){
        setMapFocus(firstIndex, false);
    }
    document.getElementById("map-dimensions").textContent = staticMap.width + " × " + staticMap.height;
}

function selectCell(x, y){
    const index = getCellIndex(x, y);

    if(staticMap.terrain[index] === 0){
        return;
    }

    if(selectedCell !== null){

        const oldIndex = getCellIndex(
            selectedCell.x, selectedCell.y
        );

        cellButtons[oldIndex].classList.remove("selected");

        cellButtons[oldIndex].setAttribute(
            "aria-pressed", "false"
        );
    }

    closeHazardDetails();

    selectedCell = {
        x: x,
        y: y
    };

    cellButtons[index].classList.add("selected");
    cellButtons[index].setAttribute("aria-pressed", "true");

    clearReportMessage();
    renderLocationDetails();
    updateRouteControls();
    loadNearbyHazards();
}

//identify cluster using its cell coordinates
function getClusterKey(cluster){
    return cluster.cells.map(function(cell){
        return cell.x + ":" + cell.y;
    }).sort().join("|");
}

//remove previous cluster highlighting
function clearClusterHighlight(){
    for(const button of cellButtons){
        button.classList.remove("cluster-highlight");
    }
}

//highlight all cells of selected cluster
function highlightCluster(cluster){
    clearClusterHighlight();

    for(const cell of cluster.cells){
        const index = getCellIndex(cell.x, cell.y);

        if(cellButtons[index]){
            cellButtons[index].classList.add("cluster-highlight");
        }
    }
}

//select or deselect a cluster
function toggleClusterHighlight(cluster){
    const key = getClusterKey(cluster);

    if(selectedClusterKey === key){
        selectedClusterKey = null;
    }

    else{
        selectedClusterKey = key;
    }

    renderClusters();
}

function renderClusters(){

    const clusterList = document.getElementById("cluster-list");
    const clusterCount = document.getElementById("cluster-count");

    clusterList.replaceChildren();
    clearClusterHighlight();

    if(!dynamicMap || !Array.isArray(dynamicMap.clusters)){
        selectedClusterKey = null;
        clusterCount.textContent = "--";
        clusterList.textContent = "Cluster data unavailable.";
        return;
    }

    const clusters = dynamicMap.clusters;
    const selectedCluster = clusters.find(function(cluster){
        return getClusterKey(cluster) === selectedClusterKey;
    });

    if(selectedCluster){
        highlightCluster(selectedCluster);
    }
    else{
        selectedClusterKey = null;
    }

    clusterCount.textContent = clusters.length + " active " +
        (clusters.length === 1 ? "cluster" : "clusters");

    if(clusters.length === 0){

        const message = document.createElement("p");

        message.className = "cluster-empty";
        message.textContent = "No active hazard clusters.";

        clusterList.appendChild(message);

        return;
    }

    for(const cluster of clusters){

        const card = document.createElement("article");
        card.className = "cluster-card";

        const heading = document.createElement("h4");
        heading.textContent = "Cluster " + cluster.id;

        const size = document.createElement("p");
        size.textContent = "Connected risky cells: " + cluster.size;

        const risk = document.createElement("p");
        risk.className = "cluster-risk";
        risk.textContent = "Combined risk score: " + cluster.totalRisk;

        const area = document.createElement("p");

        area.textContent = "Area: (" + cluster.minX + ", " + cluster.minY + ") to (" + cluster.maxX + ", " + cluster.maxY + ")";

        const cells = document.createElement("div");
        cells.className = "cluster-cells";

        for(const cell of cluster.cells){
            const location = document.createElement("span");
            location.className = "cluster-cell";
            location.textContent = "(" + cell.x + ", " + cell.y + ")";

            cells.appendChild(location);
        }

        card.appendChild(heading);
        card.appendChild(size);
        card.appendChild(risk);
        card.appendChild(area);
        card.appendChild(cells);

        const highlightButton = document.createElement("button");
        highlightButton.type = "button";
        highlightButton.className = "secondary-button cluster-highlight-button";
        const isSelected = getClusterKey(cluster) === selectedClusterKey;

        highlightButton.textContent = isSelected ? "Clear Highlight" : "Highlight on Map";

        highlightButton.setAttribute("aria-pressed", String(isSelected));

        if(isSelected){
            card.classList.add("cluster-selected");
        }

        highlightButton.addEventListener("click", function(){
            toggleClusterHighlight(cluster);
        });

        card.appendChild(highlightButton);

        clusterList.appendChild(card);
    }
}


//severity options according to admin settings
function updateSeverityOptions(){
    if(!dynamicMap){
        return;
    }

    const maxSeverity = dynamicMap.maxSeverity;

    if(!Number.isInteger(maxSeverity) || maxSeverity < 1){
        return;
    }

    const previousValue = hazardSeverity.value;

    hazardSeverity.replaceChildren();

    const placeholder = document.createElement("option");
    placeholder.value = "";
    placeholder.textContent = "Select severity";

    hazardSeverity.appendChild(placeholder);

    for(let i = 1; i <= maxSeverity; i++){
        const option = document.createElement("option");

        option.value = String(i);
        option.textContent = String(i);

        hazardSeverity.appendChild(option);
    }

    if(previousValue !== "" && Number(previousValue) <= maxSeverity){
        hazardSeverity.value = previousValue;
    }
}

//group active hazards according to their cell
function groupHazardsByCell(){
    const groups = new Map();

    for(const hazard of dynamicMap.hazards){
        const index = getCellIndex(hazard.x, hazard.y);

        if(!groups.has(index)){
            groups.set(index, []);
        }

        groups.get(index).push(hazard);
    }

    return groups;
}

//select the hazard with highest risk
function getPrimaryHazard(hazards){
    let primary = hazards[0];

    for(const hazard of hazards){
        if(hazard.risk > primary.risk || (hazard.risk === primary.risk && hazard.severity > primary.severity)){
            primary = hazard;
        }
    }

    return primary;
}

//create marker for the most risky hazard
function createHazardMarker(hazards){
    const primary = getPrimaryHazard(hazards);

    const marker = document.createElement("span");
    marker.className = "hazard-marker";

    if(primary.trusted){
        marker.classList.add("marker-trusted");
    }

    else{
        marker.classList.add("marker-pending");
    }

    const code = document.createElement("span");
    code.className = "marker-code";
    code.textContent = primary.code || "?";

    const severity = document.createElement("span");
    severity.className = "marker-severity";
    severity.textContent = primary.severity;

    if(hazards.length > 1){
        code.textContent += "+";
    }

    marker.append(code, severity);

    marker.setAttribute("aria-hidden", "true");

    return marker;
}

function renderDynamicMap(){
    renderClusters();
    updateSeverityOptions();
    const hazardGroups = groupHazardsByCell();
    for(let i = 0; i < cellButtons.length; i++){
        const button = cellButtons[i];
        const terrain = staticMap.terrain[i];
        const risk = dynamicMap.risk[i];

        const x = i % staticMap.width;
        const y = Math.floor(i / staticMap.width);
        button.classList.remove("risk-low","risk-medium","risk-high");
        const riskClass = getRiskClass(risk);

        if(terrain !== 0 && riskClass !== ""){
            button.classList.add(riskClass);
        }

        const hazards = hazardGroups.get(i) || [];

        button.replaceChildren();
        if(hazards.length > 0 && terrain !== 0){
            button.appendChild(createHazardMarker(hazards));
        }

        else if(terrain === 2){
            button.textContent = getLandmarkIcon(x, y);
        }

        let locationName = getTerrainName(terrain);

        if(terrain === 2){
            locationName = landmarkNames.get(x + ":" + y) || "Landmark";
        }

        let description = locationName + " at (" + x + ", " + y + "), Risk: " + risk;

        for(const hazard of hazards){
            description += "; " + hazard.name + ", Severity: " + hazard.severity;

            if(hazard.trusted){
                description += ", Trusted";
            }
            else{
                description += ", Pending";
            }
        }
        button.title = description;
        button.setAttribute("aria-label", description);
    }
    updateStatistics();
    renderLocationDetails();
    drawRoutes();
    updateRouteControls();
}

//show or remove outdated map warning
function setMapUnavailable(unavailable){
    staleMapWarning.hidden = !unavailable;
    cityGrid.classList.toggle("stale-map", unavailable);

    if(unavailable){
        showMessage(document.getElementById("server-status"), "Connection problem", true);
        document.getElementById("active-count").textContent = "--";
        document.getElementById("trusted-count").textContent = "--";
        document.getElementById("pending-count").textContent = "--";
        document.getElementById("day-night-status").textContent = "Unavailable";
        document.getElementById("leaderboard-list").textContent = "Leaderboard currently unavailable.";
        document.getElementById("current-user").textContent = "User unavailable";

        for(const button of cellButtons){
            const description = button.getAttribute("aria-label");

            if(description && !description.startsWith("Outdated data: ")){
                const warning = "Outdated data: " + description;
                button.setAttribute("aria-label", warning);
                button.title = warning;
            }
        }
    }
}

function updateStatistics(){
    let active = dynamicMap.hazards.length;
    let trusted = 0;
    for(const hazard of dynamicMap.hazards){
        if(hazard.trusted){
            trusted++;
        }
    }
    let pending = active - trusted;
    document.getElementById("active-count").textContent = active;
    document.getElementById("trusted-count").textContent = trusted;
    document.getElementById("pending-count").textContent = pending;
    document.getElementById("day-night-status").textContent =
        dynamicMap.isNight ? "Night Mode" : "Day Mode";
    document.getElementById("last-updated").textContent =
        "Last updated: " + new Date().toLocaleTimeString();
}

function renderLocationDetails(){
    if(selectedCell === null){
        reportButton.disabled = true;
        return;
    }
    const x = selectedCell.x;
    const y = selectedCell.y;
    const index = getCellIndex(x, y);
    const terrain = staticMap.terrain[index];
    const zone = staticMap.zone[index];
    const street = staticMap.street[index];
    locationDetails.replaceChildren();

    const details = [
        "Coordinates: (" + x + ", " + y + ")",
        "Location type: " + getTerrainName(terrain),
        "Zone: " + getAreaName(zone),
        "Street: " + getAreaName(street)
    ];

    if(terrain === 2){
        details.push("Landmark: " + getLandmarkName(x, y));
    }
    details.push("Current risk: " + (dynamicMap ? dynamicMap.risk[index] : "Unavailable"));
    for(const detail of details){
        const paragraph = document.createElement("p");
        paragraph.textContent = detail;
        locationDetails.appendChild(paragraph);
    }

    let locationName = getAreaName(street);

    if(terrain === 2){
        locationName = getLandmarkName(x, y);
    }

    reportLocation.textContent = "Reporting at " + locationName + " (" + x + ", " + y + ")";

    reportButton.disabled = !dynamicMap || !currentUser || dynamicMap.lockMode || requestInProgress;
    renderHazardList();
}

function renderHazardList(){
    hazardList.replaceChildren();
    if(!dynamicMap){
        hazardList.textContent = "Hazard data unavailable.";
        return;
    }

    if(selectedCell === null){
        hazardList.textContent = "Select a location to view active hazards.";
        return;
    }

    const hazards = dynamicMap.hazards.filter(function(hazard){
        return hazard.x === selectedCell.x && hazard.y === selectedCell.y;
    });

    if(hazards.length === 0){
        hazardList.textContent = "No active hazards at this location.";
        return;
    }

    for(const hazard of hazards){
        const card = createHazardCard(hazard);
        hazardList.appendChild(card);
    }
}

//get current hazard status
function getHazardStatus(hazard){
    if(hazard.status === 1){
        if(hazard.trusted){
            return "Active - Trusted";
        }

        return "Active - Pending";
    }

    if(hazard.status === 2){
        return "Resolved";
    }

    if(hazard.status === 3){
        return "Expired";
    }

    if(hazard.status === 4){
        return "Undone";
    }

    if(hazard.status === 5){
        return "Removed";
    }

    return "Unknown";
}

//convert event time into readable date
function formatHistoryTime(time){
    if(!time){
        return "--";
    }

    return new Date(time * 1000).toLocaleString();
}

//add text safely inside a container
function addHistoryText(container, text){
    const paragraph = document.createElement("p");
    paragraph.textContent = text;
    container.appendChild(paragraph);
}

//close selected hazard history
function closeHazardDetails(){
    selectedHazardId = null;
    hazardHistoryRequestId++;
    loadedHazardHistoryKey = "";

    hazardDetailsPanel.hidden = true;
    selectedHazardDetails.replaceChildren();
    hazardHistoryList.replaceChildren();
    hazardHistoryStatus.textContent = "";
}

//display selected hazard details and events
function renderHazardHistory(data){
    const hazard = data.hazard;

    selectedHazardDetails.replaceChildren();
    hazardHistoryList.replaceChildren();

    const heading = document.createElement("h4");
    heading.textContent = hazard.name + " #" + hazard.id;
    selectedHazardDetails.appendChild(heading);

    const details = [
        "Location: (" + hazard.x + ", " + hazard.y + ")",
        "Status: " + getHazardStatus(hazard),
        "Severity: " + hazard.severity,
        "Risk: " + hazard.risk,
        "Confirmations: " + hazard.confirms,
        "Fixed votes: " + hazard.fixedVotes,
        "Reported: " + formatHistoryTime(hazard.createdAt),
        "Expires: " + formatHistoryTime(hazard.expiresAt)
    ];

    if(data.resolvedAt > 0){
        details.push("Resolved at: " + formatHistoryTime(data.resolvedAt));
    }

    if(data.ownReport){
        details.push("This is your report.");
    }

    if(data.alreadyConfirmed){
        details.push("You have already confirmed this hazard.");
    }

    if(data.alreadyFixed){
        details.push("You have already voted Fixed.");
    }

    for(const detail of details){
        addHistoryText(selectedHazardDetails, detail);
    }

    showMessage(hazardHistoryStatus, data.count + " history events");

    for(const event of data.history){
        const card = document.createElement("div");
        card.className = "hazard-card";

        const title = document.createElement("strong");
        title.textContent = event.event;
        card.appendChild(title);

        addHistoryText(card, formatHistoryTime(event.time));
        addHistoryText(card, "Event #" + event.seq);

        hazardHistoryList.appendChild(card);
    }
}

//load selected hazard history from server
async function loadHazardHistory(force = false){
    if(selectedHazardId === null || !dynamicMap || !currentUser || previewMode){
        return;
    }
    const id = selectedHazardId;
    const order = hazardHistoryOrder.value;
    const key = mapVersion + ":" + id + ":" + order;

    if(!force && loadedHazardHistoryKey === key){
        return;
    }

    const requestId = ++hazardHistoryRequestId;

    showMessage(hazardHistoryStatus, "Loading history...");

    try{
        const data = await getHazardDetails(id, order);

        if(requestId !== hazardHistoryRequestId || selectedHazardId !== id){
            return;
        }

        if(!data.ok || !data.hazard || data.hazard.id !== id || !Array.isArray(data.history)){
            throw new Error("Invalid hazard history response.");
        }

        renderHazardHistory(data);
        loadedHazardHistoryKey = key;
    }

    catch(error){
        if(requestId !== hazardHistoryRequestId){
            return;
        }

        selectedHazardDetails.replaceChildren();
        hazardHistoryList.replaceChildren();
        loadedHazardHistoryKey = "";

        showMessage(hazardHistoryStatus, error.message, true);
    }
}

//open history of selected hazard
function openHazardDetails(id){
    if(!dynamicMap || !currentUser || previewMode){
        return;
    }

    selectedHazardId = id;
    loadedHazardHistoryKey = "";
    hazardDetailsPanel.hidden = false;
    selectedHazardDetails.replaceChildren();
    hazardHistoryList.replaceChildren();

    loadHazardHistory(true);
}

//create card for user's report or vote
function createHistoryCard(item){
    const hazard = item.hazard;
    const activity = item.activity;

    const card = document.createElement("div");
    card.className = "hazard-card";

    const heading = document.createElement("h4");
    heading.textContent = hazard.name + " #" + hazard.id;
    card.appendChild(heading);

    const details = [
        "Location: (" + hazard.x + ", " + hazard.y + ")",
        "Activity: " + activity.event,
        "Activity time: " + formatHistoryTime(activity.time),
        "Current status: " + getHazardStatus(hazard),
        "Severity: " + hazard.severity
    ];

    for(const detail of details){
        addHistoryText(card, detail);
    }

    const detailsButton = document.createElement("button");
    detailsButton.type = "button";
    detailsButton.className = "secondary-button";
    detailsButton.textContent = "View Details";

    detailsButton.addEventListener("click", function(){
        if(!dynamicMap || !currentUser || previewMode){
            return;
        }

        switchAppTab("tab-map", true);
        selectCell(hazard.x, hazard.y);
        openHazardDetails(hazard.id);

        hazardDetailsPanel.scrollIntoView({
            behavior: "smooth",
            block: "start"
         });
    });

    card.appendChild(detailsButton);

    return card;
}

//display user's reports and votes
function renderMyHistory(data){
    myReportHistory.replaceChildren();
    myVoteHistory.replaceChildren();

    confirmedHazardIds.clear();
    fixedHazardIds.clear();

    for(const item of data.votes){
        if(item.activity.eventType === 3){
            confirmedHazardIds.add(item.hazard.id);
        }

        if(item.activity.eventType === 4){
            fixedHazardIds.add(item.hazard.id);
        }
    }

    showMessage(myHistoryStatus, data.reportCount + " reports | " + data.voteCount + " votes");

    if(data.reports.length === 0){
        addHistoryText(myReportHistory, "No reports yet.");
    }

    for(const item of data.reports){
        myReportHistory.appendChild(createHistoryCard(item));
    }

    if(data.votes.length === 0){
        addHistoryText(myVoteHistory, "No votes yet.");
    }

    for(const item of data.votes){
        myVoteHistory.appendChild(createHistoryCard(item));
    }
    renderHazardList();
}

//load current user's activity from server
async function loadMyHistory(force = false){
    if(!dynamicMap || !currentUser || previewMode){
        return;
    }

    const userId = currentUser.id;
    const order = myHistoryOrder.value;
    const key = mapVersion + ":" + userId + ":" + order;

    if(!force && loadedMyHistoryKey === key){
        return;
    }

    const requestId = ++myHistoryRequestId;

    showMessage(myHistoryStatus, "Loading activity...");

    try{
        const data = await getMyHistory(order);

        if(requestId !== myHistoryRequestId || !currentUser || currentUser.id !== userId){
            return;
        }

        if(!data.ok || !Array.isArray(data.reports) || !Array.isArray(data.votes) || data.reportCount !== data.reports.length || data.voteCount !== data.votes.length){
            throw new Error("Invalid user history response.");
        }

        loadedMyHistoryKey = key;
        renderMyHistory(data);
    }

    catch(error){
        if(requestId !== myHistoryRequestId){
            return;
        }

        myReportHistory.replaceChildren();
        myVoteHistory.replaceChildren();
        loadedMyHistoryKey = "";
        confirmedHazardIds.clear();
        fixedHazardIds.clear();
        renderHazardList();

        showMessage(myHistoryStatus, error.message, true);
    }
}

//clear personal activity when connection is lost
function clearMyHistory(){
    myHistoryRequestId++;
    loadedMyHistoryKey = "";
    confirmedHazardIds.clear();
    fixedHazardIds.clear();

    myReportHistory.replaceChildren();
    myVoteHistory.replaceChildren();

    showMessage(myHistoryStatus, "Activity unavailable.");
}

function createHazardCard(hazard){
    const card = document.createElement("div");
    card.className = "hazard-card";
    const heading = document.createElement("h4");
    heading.textContent = hazard.name;
    card.appendChild(heading);
    const status = document.createElement("p");
    status.textContent = hazard.trusted ? "Trusted" : "Pending";
    status.className = hazard.trusted ?
        "trusted-label" : "pending-label";

    card.appendChild(status);
    const details = [
        "Severity: " + hazard.severity,
        "Risk: " + hazard.risk,
        "Confirmations: " + hazard.confirms,
        "Fixed votes: " + hazard.fixedVotes,
        "Reported: " + new Date(hazard.createdAt * 1000).toLocaleString(),
        "Expires: " + new Date(hazard.expiresAt * 1000).toLocaleString()
    ];

    for(const detail of details){
        const paragraph = document.createElement("p");
        paragraph.textContent = detail;
        card.appendChild(paragraph);
    }

    const actions = document.createElement("div");
    actions.className = "hazard-actions";

    const stillButton = document.createElement("button");
    stillButton.type = "button";
    stillButton.className = "secondary-button";
    stillButton.textContent = "Still There";

    const fixedButton = document.createElement("button");
    fixedButton.type = "button";
    fixedButton.className = "secondary-button";
    fixedButton.textContent = "Fixed";

    const votingDisabled = !currentUser || dynamicMap.lockMode || requestInProgress || (!previewMode && loadedMyHistoryKey !== mapVersion + ":" + currentUser?.id + ":" + myHistoryOrder.value);

    const alreadyConfirmed = confirmedHazardIds.has(hazard.id);
    const alreadyFixed = fixedHazardIds.has(hazard.id);

    stillButton.disabled = votingDisabled || currentUser?.id === hazard.reporterId || alreadyConfirmed;

    fixedButton.disabled = votingDisabled || alreadyFixed;

    if(alreadyConfirmed){
        stillButton.textContent = "Already Confirmed";
    }

    if(alreadyFixed){
        fixedButton.textContent = "Already Voted Fixed";
    }

    stillButton.addEventListener("click", function(){
        submitVote(hazard.id, "still");
    });

    fixedButton.addEventListener("click", function(){
        submitVote(hazard.id, "fixed");
    });

    const detailsButton = document.createElement("button");
    detailsButton.type = "button";
    detailsButton.className = "secondary-button";
    detailsButton.textContent = "View Details";

    detailsButton.addEventListener("click", function(){
        openHazardDetails(hazard.id);
    });

    actions.appendChild(stillButton);
    actions.appendChild(fixedButton);
    actions.appendChild(detailsButton);
    card.appendChild(actions);

    return card;
}


//show area hierarchy and current risks
function renderAreas(areas){
    areaList.replaceChildren();

    const types = ["", "City", "Zone", "Street", "Landmark"];

    for(const area of areas){

        const row = document.createElement("div");
        row.className = "area-row";

        if(areaView === "outline"){
            row.style.paddingLeft = (8 + area.depth * 12) + "px";
        }

        const details = document.createElement("div");

        const name = document.createElement("strong");
        name.textContent = area.name;

        const type = document.createElement("span");
        type.className = "area-type";
        type.textContent = types[area.kind];

        details.append(name, type);

        const risk = document.createElement("span");
        risk.className = "area-risk";
        risk.textContent = "Risk " + area.totalRisk;

        if(area.totalRisk > 0){
            risk.classList.add("area-risk-active");
        }

        row.append(details, risk);
        areaList.appendChild(row);
    }
}

//load current area totals from server
async function loadAreas(force = false){
    if(!dynamicMap){
        clearAreas();
        return;
    }

    if(!force && loadedAreaVersion === mapVersion){
        return;
    }

    const requestId = ++areaRequestId;
    const version = mapVersion;
    const view = areaView;

    try{
        const data = await getAreas(view);
        if(requestId !== areaRequestId || !dynamicMap || version !== mapVersion){
            return;
        }

        if(!Array.isArray(data.areas) || data.view !== view){
            throw new Error("Invalid area data.");
        }

        updateAreaNames(data.areas);
        updateLandmarkIcons();

        if(locationCategories.children.length === 0){
            renderLocationCategories();
        }

        renderAreas(data.areas);
        loadedAreaVersion = version;
        renderLocationDetails();

        areaStatus.textContent = data.areas.length + " areas";
    }
    catch(error){
        if(requestId !== areaRequestId){
            return;
        }

        loadedAreaVersion = -1;
        areaList.replaceChildren();
        areaStatus.textContent = error.message;
    }
}

//switch between preorder and level order
function changeAreaView(view){
    areaView = view;

    areaOutlineButton.setAttribute("aria-pressed", String(view === "outline"));
    areaLevelsButton.setAttribute("aria-pressed", String(view === "levels"));

    areaList.replaceChildren();
    areaStatus.textContent = "Loading areas...";

    loadAreas(true);
}

//clear unavailable area data
function clearAreas(){
    areaRequestId++;
    loadedAreaVersion = -1;

    areaList.replaceChildren();
    areaStatus.textContent = "Area data unavailable.";
    selectedCategory = null;
    locationCategories.replaceChildren();
    categoryLocations.replaceChildren();
    exploreStatus.textContent = "Locations currently unavailable.";
}

//display hazard information
function createInsightHazardCard(hazard, distance = null){
    const card = document.createElement("div");
    card.className = "insight-hazard-card";

    const heading = document.createElement("div");
    heading.className = "insight-hazard-heading";

    const name = document.createElement("strong");
    name.textContent = hazard.name;

    const severity = document.createElement("span");
    severity.className = "insight-risk";
    severity.textContent = "Severity " + hazard.severity;

    heading.append(name, severity);

    const location = document.createElement("p");
    location.textContent = `Location (${hazard.x}, ${hazard.y})`;

    const details = document.createElement("p");
    details.textContent = "Risk " + hazard.risk + " | ";

    if(hazard.trusted){
        details.textContent += "Trusted";
    }
    else{
        details.textContent += "Pending";
    }

    card.append(heading, location, details);

    if(distance !== null){
        const distanceText = document.createElement("p");

        if(distance === 0){
            distanceText.textContent = "At selected location";
        }
        else if(distance === 1){
            distanceText.textContent = "1 walking step away";
        }
        else{
            distanceText.textContent = distance + " walking steps away";
        }

        card.appendChild(distanceText);
    }

    return card;
}

//display rankings received from backend
function renderRiskRankings(items, container){
    container.replaceChildren();

    let rank = 1;

    for(const item of items){
        const row = document.createElement("div");
        row.className = "insight-ranking-row";

        const position = document.createElement("span");
        position.className = "insight-rank";
        position.textContent = rank;

        const name = document.createElement("strong");
        name.className = "insight-ranking-name";
        name.textContent = item.name;

        const risk = document.createElement("span");
        risk.className = "insight-risk";
        risk.textContent = "Risk " + item.totalRisk;

        if(item.totalRisk > 0){
            risk.classList.add("insight-risk-active");
        }

        row.append(position, name, risk);
        container.appendChild(row);

        rank++;
    }
}

//load nearby hazards for selected location
async function loadNearbyHazards(force = false){
    if(!dynamicMap || !selectedCell){
        clearNearbyHazards();
        return;
    }

    const x = selectedCell.x;
    const y = selectedCell.y;
    const steps = Number(nearbySteps.value);
    const version = mapVersion;

    const key = `${version}:${x}:${y}:${steps}`;

    if(!force && loadedNearbyKey === key){
        return;
    }

    const requestId = ++nearbyRequestId;

    nearbyList.replaceChildren();
    nearbyStatus.textContent = "Finding nearby hazards...";

    try{
        const data = await getNearbyHazards(x, y, steps);

        if(requestId !== nearbyRequestId || !dynamicMap || version !== mapVersion){
            return;
        }

        if(data.ok !== true || !Array.isArray(data.hazards) || data.x !== x || data.y !== y || data.steps !== steps){
            throw new Error("Invalid nearby hazard data.");
        }

        nearbyList.replaceChildren();

        for(const item of data.hazards){
            nearbyList.appendChild(createInsightHazardCard(item.hazard, item.distance));
        }

        loadedNearbyKey = key;

        if(data.hazards.length === 0){
            nearbyStatus.textContent = "No reported hazards within this distance.";
        }
        else{
            nearbyStatus.textContent = data.hazards.length + " nearby hazard(s)";
        }
    }
    catch(error){
        if(requestId !== nearbyRequestId){
            return;
        }

        loadedNearbyKey = "";
        nearbyList.replaceChildren();
        nearbyStatus.textContent = error.message;
    }
}

//load city risk rankings and sorted hazards
async function loadInsights(force = false){
    if(!dynamicMap){
        clearInsights();
        return;
    }

    if(!force && loadedInsightVersion === mapVersion){
        return;
    }

    const requestId = ++insightRequestId;
    const version = mapVersion;
    const order = hazardSort.value;

    try{
        const results = await Promise.all([
            getHotZones(),
            getDangerRankings(),
            getSortedHazards(order)
        ]);

        if(requestId !== insightRequestId || !dynamicMap || version !== mapVersion || order !== hazardSort.value){
            return;
        }

        const hotZones = results[0];
        const danger = results[1];
        const hazards = results[2];

        if(hotZones.ok !== true || danger.ok !== true || hazards.ok !== true || !Array.isArray(hotZones.zones) || !Array.isArray(danger.streets) || !Array.isArray(hazards.hazards) || hazards.sort !== order){
            throw new Error("Invalid safety insight data.");
        }

        renderRiskRankings(hotZones.zones, hotZonesList);
        renderRiskRankings(danger.streets, dangerList);

        sortedHazardsList.replaceChildren();

        for(const hazard of hazards.hazards){
            sortedHazardsList.appendChild(createInsightHazardCard(hazard));
        }

        hotZonesStatus.textContent = hotZones.zones.length + " ranked zones";
        dangerStatus.textContent = danger.streets.length + " ranked streets";

        if(hazards.hazards.length === 0){
            sortedHazardsStatus.textContent = "No active hazard reports.";
        }
        else{
            sortedHazardsStatus.textContent = hazards.hazards.length + " active hazard(s)";
        }

        loadedInsightVersion = version;
    }
    catch(error){
        if(requestId !== insightRequestId){
            return;
        }

        clearInsights();
        hotZonesStatus.textContent = error.message;
        dangerStatus.textContent = error.message;
        sortedHazardsStatus.textContent = error.message;
    }
}

//clear nearby results
function clearNearbyHazards(){
    nearbyRequestId++;
    loadedNearbyKey = "";

    nearbyList.replaceChildren();

    if(!dynamicMap){
        nearbyStatus.textContent = "Nearby hazard data unavailable.";
    }
    else{
        nearbyStatus.textContent = "Select a road or landmark.";
    }
}

//clear unavailable city insights
function clearInsights(){
    insightRequestId++;
    loadedInsightVersion = -1;

    hotZonesList.replaceChildren();
    dangerList.replaceChildren();
    sortedHazardsList.replaceChildren();

    hotZonesStatus.textContent = "Hot zone data unavailable.";
    dangerStatus.textContent = "Street ranking data unavailable.";
    sortedHazardsStatus.textContent = "Hazard data unavailable.";
}

async function loadStaticMap(){
    const data = await getStaticMap();
    if(!Number.isInteger(data.width) || !Number.isInteger(data.height) || data.width <= 0 || data.height <= 0 || data.width > 256 || data.height > 256){
        throw new Error("Invalid map dimensions.");
    }
    const totalCells = data.width * data.height;
    if(!Array.isArray(data.terrain) || !Array.isArray(data.zone) || !Array.isArray(data.street) || data.terrain.length !== totalCells || data.zone.length !== totalCells || data.street.length !== totalCells){
        throw new Error("Invalid static map data.");
    }

    staticMap = data;
    selectedCell = null;
    renderStaticMap();
}

async function loadDynamicMap(){
    const data = await getDynamicMap(mapVersion);
    if(data.unchanged === true){
        document.getElementById("last-updated").textContent = "Last checked: " + new Date().toLocaleTimeString();
        await loadAreas();
        await Promise.all([
            loadInsights(),
            loadNearbyHazards(),
            loadHazardHistory(),
            loadMyHistory()
        ]);
        return;
    }
    const totalCells = staticMap.width * staticMap.height;
    if(!Array.isArray(data.risk) || data.risk.length !== totalCells || !Array.isArray(data.hazards) || !Array.isArray(data.clusters) || !Number.isSafeInteger(data.version)){
        throw new Error("Invalid dynamic map data.");
    }
    const versionChanged = mapVersion !== data.version;
    dynamicMap = data;
    mapVersion = data.version;

    if(versionChanged && (routeData || routeLoading)){
        invalidateRoute("Map updated. Compare routes again.");
    }
    if(Number.isInteger(data.refreshSeconds) && data.refreshSeconds > 0){
        refreshSeconds = data.refreshSeconds;
    }

    renderDynamicMap();
    setMapUnavailable(false);
    if(routeMessage.textContent.trim() === "Connection lost. Route information unavailable."){
        showMessage(routeMessage, "Connection restored. Compare routes again.");
    }
    await loadAreas();
    await Promise.all([
        loadInsights(),
        loadNearbyHazards(),
        loadHazardHistory(),
        loadMyHistory()
    ]);
    if(dynamicMap.lockMode){
        showMessage(mapMessage, "Reporting and voting are temporarily locked.", true);
    }
    else{
        showMessage(mapMessage, "");
    }
}

async function pollMap(){
    try{
        if(!requestInProgress){
            requestInProgress = true;

            try{
                await loadDynamicMap();
                await refreshCurrentUser();
                await loadLeaderboard();

                showMessage(document.getElementById("server-status"), "Server connected");
            }
            finally{
                requestInProgress = false;
                renderLocationDetails();
                updateUndoControls();
            }
        }
    }
    catch(error){
        showMessage(mapMessage, error.message, true);
        showMessage(document.getElementById("server-status"), "Connection problem", true);

        dynamicMap = null;
        mapVersion = -1;
        setMapUnavailable(true);
        renderClusters();
        clearAreas();
        clearInsights();
        clearNearbyHazards();
        closeHazardDetails();
        clearMyHistory();
        clearPlaceSuggestions(true);
        clearPlaceSuggestions(false);
        updateRouteControls();

        renderLocationDetails();
        updateUndoControls();

        invalidateRoute("Connection lost. Route information unavailable.");
    }
    finally{
        pollingTimer = setTimeout(pollMap, refreshSeconds * 1000);
    }
}

function startPolling(){
    clearTimeout(pollingTimer);
    pollingTimer = setTimeout(pollMap, refreshSeconds * 1000);
}

function stopPolling(){
    clearTimeout(pollingTimer);
}

function testMap(){
    const width = 20;
    const height = 20;
    staticMap = {
        width: width,
        height: height,
        terrain: [],
        zone: [],
        street: []
    };

    for(let y = 0; y < height; y++){
        for(let x = 0; x < width; x++){
            const isRoad = x % 5 === 2 || y % 5 === 2;
            const zone = Math.floor(y / 10) * 4 + Math.floor(x / 5) + 1;
            staticMap.terrain.push(isRoad ? 1 : 0);
            staticMap.zone.push(zone);
            staticMap.street.push(isRoad ? 9 : 0);
        }
    }

    const landmarks = [[2, 3], [7, 3], [12, 4], [17, 4], [3, 12], [7, 14], [12, 14], [17, 14], [4, 7], [14, 7], [9, 17], [14, 17]];

    for(const landmark of landmarks){
        const index = getCellIndex(landmark[0], landmark[1]);
        staticMap.terrain[index] = 2;
    }

    const now = Math.floor(Date.now() / 1000);
    dynamicMap = {
        version: 1,
        isNight: false,
        refreshSeconds: 2,
        maxSeverity: 5,
        lockMode: false,
        risk: new Array(width * height).fill(0),
        hazards: [
            {
                id: 1,
                reporterId: 2,
                x: 2,
                y: 3,
                type: 1,
                name: "Pothole",
                code: "PT",
                severity: 4,
                risk: 2,
                confirms: 0,
                fixedVotes: 0,
                trusted: false,
                createdAt: now,
                expiresAt: now + 86400
            },
            {
                id: 2,
                reporterId: 3,
                x: 7,
                y: 8,
                type: 2,
                name: "Open Manhole",
                code: "MH",
                severity: 5,
                risk: 5,
                confirms: 2,
                fixedVotes: 0,
                trusted: true,
                createdAt: now,
                expiresAt: now + 86400
            }
                ],
        clusters: [
            {
                id: 1,
                size: 1,
                totalRisk: 2,
                minX: 2,
                minY: 3,
                maxX: 2,
                maxY: 3,
                cells: [
                    {x: 2, y: 3}
                ]
            },
            {
                id: 2,
                size: 1,
                totalRisk: 5,
                minX: 7,
                minY: 8,
                maxX: 7,
                maxY: 8,
                cells: [
                    {x: 7, y: 8}
                ]
            }
        ]
    };

    for(const hazard of dynamicMap.hazards){
        const index = getCellIndex(hazard.x, hazard.y);
        dynamicMap.risk[index] = hazard.risk;
    }

    renderStaticMap();
    renderDynamicMap();
    document.getElementById("current-user").textContent = "Preview mode";

    document.getElementById("server-status").textContent = "Test data";

    showMessage(mapMessage, "Frontend preview only — not live community data.");
}

function showConfirmation(title, message, buttonText){
    const dialog = document.getElementById("confirmation-dialog");
    if(dialog.open){
        return Promise.resolve(false);
    }

    document.getElementById("confirmation-title").textContent = title;
    document.getElementById("confirmation-message").textContent = message;
    document.getElementById("confirmation-button").textContent = buttonText;

    dialog.returnValue = "";

    return new Promise((resolve) => {
        dialog.addEventListener("close", () => {
            resolve(dialog.returnValue === "confirm");
        }, {once: true});

        dialog.showModal();
    });
}

async function submitReport(event){
    event.preventDefault();
    clearReportMessage();
    if(requestInProgress){
        return;
    }
    if(!currentUser || !dynamicMap || !selectedCell){
        showMessage(reportMessage, "Select a location and sign in first.", true);
        return;
    }
    if(dynamicMap.lockMode){
        showMessage(reportMessage, "Reporting is temporarily locked.", true);
        return;
    }
    const type = Number(hazardType.value);
    const severity = Number(hazardSeverity.value);

    if(!Number.isInteger(type) || type < 1 || type > 8){
        showMessage(reportMessage, "Select a valid hazard type.", true);
        return;
    }
    if(!Number.isInteger(severity) || severity < 1 || severity > dynamicMap.maxSeverity){
        showMessage(reportMessage, "Select a valid severity.", true);
        return;
    }

    const x = selectedCell.x;
    const y = selectedCell.y;

    requestInProgress = true;
    renderLocationDetails();
    updateUndoControls();
    try{
        const data = await reportHazard(x, y, type, severity);
        clearReportMessage();
        showMessage(reportMessage, data.message || "Report submitted successfully.");
        reportMessageTimer = setTimeout(clearReportMessage, 5000);
        reportForm.reset();
    }

    catch(error){
        showMessage(reportMessage, error.message, true);
    }

    finally{
        try{
            await loadDynamicMap();
            await refreshCurrentUser();
        }
        catch(error){
            currentUser = null;
            dynamicMap = null;
            mapVersion = -1;
            setMapUnavailable(true);
            renderClusters();
            clearAreas();
            clearInsights();
            clearNearbyHazards();
            closeHazardDetails();
            clearMyHistory();
            clearPlaceSuggestions(true);
            clearPlaceSuggestions(false);
            updateRouteControls();

            showMessage(mapMessage, "Unable to refresh map and user information.", true);
            invalidateRoute("Connection lost. Route information unavailable.");
        }

        requestInProgress = false;

        renderLocationDetails();
        updateUndoControls();
        }
    }

async function submitVote(id, action){
    if(requestInProgress){
        return;
    }
    if(!currentUser || !dynamicMap){
        showMessage(mapMessage, "Please sign in first.", true);
        return;
    }
    if(dynamicMap.lockMode){
        showMessage(mapMessage, "Voting is temporarily locked.", true);
        return;
    }
    if(action !== "still" && action !== "fixed"){
        return;
    }
    requestInProgress = true;
    renderLocationDetails();
    updateUndoControls();
    try{
        const data = await confirmHazard(id, action);
        showMessage(mapMessage, data.message || "Vote submitted successfully.");
    }

    catch(error){
        showMessage(mapMessage, error.message, true);
    }

    finally{
    try{
        await loadDynamicMap();
        await refreshCurrentUser();
    }
    catch(error){
        currentUser = null;
        dynamicMap = null;
        mapVersion = -1;
        setMapUnavailable(true);
        renderClusters();
        clearAreas();
        clearInsights();
        clearNearbyHazards();
        closeHazardDetails();
        clearMyHistory();
        clearPlaceSuggestions(true);
        clearPlaceSuggestions(false);
        updateRouteControls();

        showMessage(mapMessage, "Unable to refresh map and user information.", true);
        invalidateRoute("Connection lost. Route information unavailable.");
    }

    requestInProgress = false;

    renderLocationDetails();
    updateUndoControls();
    }
}

async function submitUndo(){
    if(requestInProgress || !currentUser || !dynamicMap || !currentUser.undoTarget){
        return;
    }

    if(dynamicMap.lockMode && currentUser.role !== "admin"){
        showMessage(undoMessage, "Undo is temporarily locked.", true);
        return;
    }

    const target = currentUser.undoTarget;

    const confirmed = await showConfirmation(
        "Undo hazard report?",
        `Are you sure you want to undo your report #${target.id} at (${target.x}, ${target.y})? It will be removed from the active map.`,
        "Yes, Undo"
    );

    if(!confirmed){
        return;
    }

    if(requestInProgress || !currentUser || !dynamicMap || !currentUser.undoTarget || currentUser.undoTarget.id !== target.id){
        showMessage(undoMessage, "Report is no longer available to undo.", true);
        return;
    }

    if(dynamicMap.lockMode && currentUser.role !== "admin"){
        showMessage(undoMessage, "Undo is temporarily locked.", true);
        return;
    }

    requestInProgress = true;
    renderLocationDetails();
    updateUndoControls();

    try{
        const data = await undoHazard(target.id);
        currentUser.undoTarget = null;
        clearReportMessage();
        showMessage(undoMessage, data.message || "Report undone successfully.");
    }
    catch(error){
        showMessage(undoMessage, error.message, true);
    }
    finally{
        try{
            await loadDynamicMap();
            await refreshCurrentUser();
        }
        catch(error){
            currentUser = null;
            dynamicMap = null;
            mapVersion = -1;
            setMapUnavailable(true);
            renderClusters();
            clearAreas();
            clearInsights();
            clearNearbyHazards();
            closeHazardDetails();
            clearMyHistory();
            clearPlaceSuggestions(true);
            clearPlaceSuggestions(false);
            updateRouteControls();

            showMessage(mapMessage, "Unable to refresh map and user information.", true);
            invalidateRoute("Connection lost. Route information unavailable.");
        }

        requestInProgress = false;

        renderLocationDetails();
        updateUndoControls();
    }
}

async function handleLogout(){
    if(requestInProgress){
        return;
    }
    requestInProgress = true;
    stopPolling();
    closeHazardDetails();
    clearMyHistory();
    try{
        if(sessionStorage.getItem("aegis_token")){
            await logout();
        }
    }
    catch(error){
        console.error(error.message);
    }
    finally{
        sessionStorage.removeItem("aegis_token");
        currentUser = null;

        sessionStorage.setItem("logout_message", "You have been logged out.");
        window.location.replace("index.html");
    }
}

reportForm.addEventListener("submit", submitReport);
undoButton.addEventListener("click", submitUndo);

//undo report using keyboard shortcut
document.addEventListener("keydown", function(event){
    if(event.key.toLowerCase() !== "u" || event.repeat || event.ctrlKey || event.altKey || event.metaKey || event.shiftKey || event.defaultPrevented || event.isComposing){
        return;
    }

    if(!cityGrid.contains(document.activeElement)){
        return;
    }

    if(undoButton.disabled || requestInProgress){
        return;
    }

    event.preventDefault();
    submitUndo();
});

document.getElementById("logout-button")
    .addEventListener("click", handleLogout);



function renderLeaderboard(users){
    const list = document.getElementById("leaderboard-list");
    list.textContent = "";

    if(users.length === 0){
        list.textContent = "No community contributors yet.";
        return;
    }

    for(const user of users){
        const row = document.createElement("div");
        row.className = "leaderboard-row";

        const rank = document.createElement("span");
        rank.className = "leaderboard-rank";
        rank.textContent = user.rank;

        const username = document.createElement("span");
        username.className = "leaderboard-username";
        username.textContent = user.username;

        const reputation = document.createElement("span");
        reputation.className = "leaderboard-reputation";
        reputation.textContent = user.reputation + " pts";
        row.appendChild(rank);
        row.appendChild(username);
        row.appendChild(reputation);
        list.appendChild(row);
    }
}

async function loadLeaderboard(){
    const list = document.getElementById("leaderboard-list");
    try{
        const data = await getLeaderboard(10);
        if(data.ok !== true || !Array.isArray(data.leaderboard)){
            throw new Error("Invalid leaderboard response.");
        }
        renderLeaderboard(data.leaderboard);
    }
    catch(error){
        list.textContent = "Leaderboard currently unavailable.";
        console.error(error);
    }
}

function testLeaderboard(){
    const users = [
        {rank: 1, userId: 1, username: "Maham", reputation: 25},
        {rank: 2, userId: 2, username: "Zara", reputation: 20},
        {rank: 3, userId: 3, username: "Ali", reputation: 15},
        {rank: 4, userId: 4, username: "Sara", reputation: 12},
        {rank: 5, userId: 5, username: "Ahmed", reputation: 8}
    ];
    renderLeaderboard(users);
}

async function initializeMap(){
    const token = sessionStorage.getItem("aegis_token");
    if(!token){
        window.location.replace("index.html");
        return;
    }
    try{
        await refreshCurrentUser();
        await loadStaticMap();
        await loadDynamicMap();
        updateUndoControls();
        showMessage(document.getElementById("server-status"), "Server connected");
        startPolling();
    }
    catch(error){
        stopPolling();

        dynamicMap = null;
        mapVersion = -1;
        setMapUnavailable(true);

        renderClusters();
        clearAreas();
        clearInsights();
        clearNearbyHazards();
        closeHazardDetails();
        clearMyHistory();
        clearPlaceSuggestions(true);
        clearPlaceSuggestions(false);
        updateRouteControls();
        reportButton.disabled = true;
        updateUndoControls();

        showMessage(mapMessage, error.message, true);
        showMessage(document.getElementById("server-status"), "Connection problem", true);
    }
}

const appTabs = document.querySelectorAll(".app-tab");
const appViews = document.querySelectorAll(".app-view");

//show selected application tab
function switchAppTab(tabId, moveFocus = false){
    const selectedTab = document.getElementById(tabId);

    if(!selectedTab){
        return;
    }

    const viewId = selectedTab.getAttribute("aria-controls");

    for(const tab of appTabs){
        const isSelected = tab.id === tabId;

        tab.classList.toggle("active", isSelected);
        tab.setAttribute("aria-selected", String(isSelected));
        tab.tabIndex = isSelected ? 0 : -1;
    }

    for(const view of appViews){
        view.hidden = view.id !== viewId;
    }

    if(moveFocus){
        selectedTab.focus();
    }
}

//handle mouse and keyboard navigation
appTabs.forEach(function(tab, index){
    tab.addEventListener("click", function(){
        switchAppTab(tab.id);
    });

    tab.addEventListener("keydown", function(event){
        let nextIndex = index;
        if(event.key === "ArrowRight"){
            nextIndex = (index + 1) % appTabs.length;
        }
        else if(event.key === "ArrowLeft"){
            nextIndex = (index - 1 + appTabs.length) % appTabs.length;
        }
        else if(event.key === "Home"){
            nextIndex = 0;
        }
        else if(event.key === "End"){
            nextIndex = appTabs.length - 1;
        }
        else{
            return;
        }
        event.preventDefault();
        switchAppTab(appTabs[nextIndex].id, true);
    });
});

startSearch.addEventListener("input", function(){
    schedulePlaceSearch(true);
});

endSearch.addEventListener("input", function(){
    schedulePlaceSearch(false);
});

setStartButton.addEventListener("click", function(){
    setRoutePoint(true);
});

setEndButton.addEventListener("click", function(){
    setRoutePoint(false);
});

compareRoutesButton.addEventListener("click", compareRoutes);
clearRouteButton.addEventListener("click", clearRoute);

areaOutlineButton.addEventListener("click", function(){
    changeAreaView("outline");
});

areaLevelsButton.addEventListener("click", function(){
    changeAreaView("levels");
});

nearbySteps.addEventListener("change", function(){
    loadNearbyHazards(true);
});

hazardSort.addEventListener("change", function(){
    sortedHazardsList.replaceChildren();
    sortedHazardsStatus.textContent = "Loading hazards...";

    loadInsights(true);
});

hazardType.addEventListener("change", clearReportMessage);
hazardSeverity.addEventListener("change", clearReportMessage);

hazardHistoryOrder.addEventListener("change", function(){
    loadHazardHistory(true);
});

closeHazardDetailsButton.addEventListener("click", closeHazardDetails);

myHistoryOrder.addEventListener("change", function(){
    loadMyHistory(true);
});

const previewMode = new URLSearchParams(window.location.search).get("preview") === "true";

if(previewMode){
    testMap();
    testLeaderboard();
}
else{
    initializeMap();
}
