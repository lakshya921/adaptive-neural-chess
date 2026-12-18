var Module = Module || {};
Module.arguments = Module.arguments || [];
Module.print = Module.print || console.log.bind(console);
Module.printErr = Module.printErr || console.error.bind(console);

Module.locateFile = function(path, prefix) {
    if (path.endsWith('.wasm')) {
        return prefix + path;
    }
    return prefix + path;
};

Module.onRuntimeInitialized = function() {
    if (Module.onRuntimeInitializedCallback) {
        Module.onRuntimeInitializedCallback();
    }
};

Module.INITIAL_MEMORY = 64 * 1024 * 1024;
Module.MAXIMUM_MEMORY = 512 * 1024 * 1024;