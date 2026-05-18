// Global Module configuration for Emscripten
var Module = {
    print: (function() {
        return function(text) {
            if (arguments.length > 1) text = Array.prototype.slice.call(arguments).join(' ');
            console.log(text);
            const output = document.getElementById('outputDisplay');
            if (output) {
                output.textContent += text + "\n";
                // Auto-scroll to bottom
                output.parentElement.scrollTop = output.parentElement.scrollHeight;
            }
        };
    })(),
    printErr: function(text) {
        if (arguments.length > 1) text = Array.prototype.slice.call(arguments).join(' ');
        console.error(text);
    },
    onRuntimeInitialized: function() {
        // Update UI
        const statusDot = document.querySelector('.dot');
        const statusText = document.getElementById('statusText');
        if (statusDot) statusDot.classList.add('ready');
        if (statusText) statusText.textContent = "Wasm Ready";
        
        // Initialize C++ System via Wasm Wrapper
        Module.ccall('initSystem', null, [], []);
        
        const output = document.getElementById('outputDisplay');
        if (output) output.textContent += "System Initialized.\nReady for commands.\n-------------------\n";
        
        setupEventListeners();
    }
};

function clearConsole() {
    const output = document.getElementById('outputDisplay');
    if (output) output.textContent = '';
}

function setupEventListeners() {
    // 1. Enter Vehicle
    const btnEnter = document.getElementById('btnEnter');
    if (btnEnter) {
        btnEnter.addEventListener('click', () => {
            const plate = document.getElementById('plateInput').value.trim();
            const type = parseInt(document.getElementById('typeSelect').value, 10);
            
            if (!plate) {
                Module.print("Error: Please enter a license plate.");
                return;
            }
            
            clearConsole();
            Module.print(`> Processing Entry for ${plate}...`);
            Module.ccall('wasm_enter', null, ['string', 'number'], [plate, type]);
            document.getElementById('plateInput').value = '';
        });
    }

    // 2. Exit Vehicle
    const btnExit = document.getElementById('btnExit');
    if (btnExit) {
        btnExit.addEventListener('click', () => {
            const plate = document.getElementById('actionPlateInput').value.trim();
            if (!plate) {
                Module.print("Error: Please enter a license plate.");
                return;
            }
            clearConsole();
            Module.print(`> Processing Exit for ${plate}...`);
            Module.ccall('wasm_exitV', null, ['string'], [plate]);
        });
    }

    // 2b. Search Plate
    const btnSearch = document.getElementById('btnSearch');
    if (btnSearch) {
        btnSearch.addEventListener('click', () => {
            const plate = document.getElementById('actionPlateInput').value.trim();
            if (!plate) {
                Module.print("Error: Enter plate in the box above.");
                return;
            }
            clearConsole();
            Module.print(`> Searching for ${plate}...`);
            Module.ccall('wasm_searchPlate', null, ['string'], [plate]);
        });
    }

    // 3. Undo
    const btnUndo = document.getElementById('btnUndo');
    if (btnUndo) {
        btnUndo.addEventListener('click', () => {
            clearConsole();
            Module.print("> Undoing last action...");
            Module.ccall('wasm_undo', null, [], []);
        });
    }

    // 4. Show Active
    const btnActive = document.getElementById('btnActive');
    if (btnActive) {
        btnActive.addEventListener('click', () => {
            clearConsole();
            Module.print("> Active Vehicles:");
            Module.ccall('wasm_showActive', null, [], []);
        });
    }

    // 5. Slot Map
    const btnMap = document.getElementById('btnMap');
    if (btnMap) {
        btnMap.addEventListener('click', () => {
            clearConsole();
            Module.print("> Slot Map:");
            Module.ccall('wasm_showSlots', null, [], []);
        });
    }

    // 6. Full Report
    const btnReport = document.getElementById('btnReport');
    if (btnReport) {
        btnReport.addEventListener('click', () => {
            clearConsole();
            Module.print("> System Report (Sorted by Revenue):");
            Module.ccall('wasm_report', null, ['number'], [1]);
        });
    }
}
