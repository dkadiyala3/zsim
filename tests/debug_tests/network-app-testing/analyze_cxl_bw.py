import pandas as pd

def calculate_column_averages(filename):
    """
    Read CSV file and calculate averages for all columns except 'phases'
    """
    try:
        # Read CSV file, skipping comment lines that start with #
        df = pd.read_csv(filename, comment='#')

        # Remove the phases column from calculations
        data_columns = df.drop('phases', axis=1)

        # Calculate averages for each column
        averages = data_columns.mean()

        # Display results
        print("Column Averages:")
        print("=" * 40)
        for column, avg in averages.items():
            print(f"{column:10}: {avg:.3f}")

        print(f"\nTotal data points: {len(df)} rows")

        return averages

    except FileNotFoundError:
        print(f"Error: File '{filename}' not found.")
        return None
    except Exception as e:
        print(f"Error reading file: {e}")
        return None

# Main execution
if __name__ == "__main__":
    import sys

    if len(sys.argv) != 2:
        print("Usage: python script.py <filename>")
        print("Example: python script.py input.csv")
        sys.exit(1)

    filename = sys.argv[1]
    averages = calculate_column_averages(filename)

    # Optional: Save results to a file
    if averages is not None:
        output_filename = filename.replace('.csv', '_averages.txt')
        with open(output_filename, "w") as f:
            f.write("Column Averages:\n")
            f.write("=" * 40 + "\n")
            for column, avg in averages.items():
                f.write(f"{column:10}: {avg:.3f}\n")
        print(f"\nResults also saved to '{output_filename}'")