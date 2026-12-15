"""Run the pinned Espressif NVS generator with the current Python interpreter."""
import runpy

if __name__ == "__main__":
    runpy.run_module("esp_idf_nvs_partition_gen", run_name="__main__")
